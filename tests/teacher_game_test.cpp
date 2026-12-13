#include <core/game/opening.hpp>
#include <players/classical/alpha_beta_player.hpp>
#include <players/classical/mcts_player.hpp>
#include <training/self_play/self_play_game.hpp>
#include <training/self_play/teacher_game.hpp>

#include <gtest/gtest.h>

namespace pretahovana::training {
namespace {

using Geometry = HexGeometry<2>;
using Sample = TrainingSample<Geometry>;
constexpr std::uint32_t opening_seed = 19;
const MctsTeacherOptions mcts{
    .search = {.uct_exploration = 1.4, .simulation_limit = 24, .seed = 28}};

// Every adjacent pair of snapshots identifies the played hole. The final board has one vacancy before play.
Move played_move(const std::vector<Sample>& samples, std::size_t i) {
    const auto& row = samples.at(i);
    const Bitboard after = i + 1 == samples.size() ? Geometry::valid_cell_mask
                                                   : samples[i + 1].own | samples[i + 1].opponent;
    const Bitboard placed = after & ~(row.own | row.opponent);
    EXPECT_EQ(std::popcount(placed), 1);
    return Move{static_cast<std::uint8_t>(std::countr_zero(placed))};
}

template <class VerifyDecision>
void check_game(const TrainingGame<Geometry>& game, VerifyDecision verify) {
    auto board = generate_opening<Geometry>(opening_seed).board;
    Side side = Side::first;
    ASSERT_EQ(game.samples.size(), Geometry::board_size - 4);
    EXPECT_EQ(game.metadata.seed, opening_seed);
    EXPECT_EQ(game.metadata.opening_group, PositionKey::from(board, side).hash());
    for (std::size_t i = 0; i < game.samples.size(); ++i) {
        const auto& row = game.samples[i];
        const auto key = PositionKey::from(board, side);
        EXPECT_EQ(row.game_id, game.metadata.game_id);
        EXPECT_EQ(row.ply, 4 + i);
        EXPECT_EQ(row.to_move, side);
        EXPECT_EQ(row.own, key.own);
        EXPECT_EQ(row.opponent, key.opponent);
        const auto move = played_move(game.samples, i);
        ASSERT_LT(move.hole, row.policy.size());
        EXPECT_GT(row.policy[move.hole], 0);
        verify(board, side, row, move);
        const auto next = board.play(side, move);
        ASSERT_TRUE(next);
        side = *next;
    }
    ASSERT_TRUE(board.is_terminal());
    for (const auto& row : game.samples) {
        ASSERT_TRUE(row.value);
        EXPECT_FLOAT_EQ(*row.value,
                        static_cast<float>(board.score(row.to_move)) / Geometry::board_size);
    }
}

class UniformSelfPlayModel final : public PolicyValuePredictor<Geometry> {
public:
    UniformSelfPlayModel() : PolicyValuePredictor("fixed-test-model") {}

private:
    Prediction predict_nonterminal(const Position& position) const override {
        Prediction prediction{.value = 0.125};
        const auto legal = position.board.legal_moves();
        for (auto holes = legal; holes; holes &= holes - 1) {
            prediction.priors[std::countr_zero(holes)] = 1.0 / std::popcount(legal);
        }
        return prediction;
    }
};

TEST(TeacherGameTest, SelfPlayRecordsBothSeatsFromOneFrozenModelAndItsRootVisits) {
    SelfPlayOptions<Geometry> options{.mcts = mcts,
                                      .noise = {.alpha = 0.4, .fraction = 0.25},
                                      .model = std::make_shared<UniformSelfPlayModel>()};
    options.mcts.sample_visits = true;
    options.mcts.temperature.greedy_from_ply = 9;
    const auto game = collect_teacher_game(91, opening_seed, options);
    ASSERT_TRUE(game);
    EXPECT_EQ(game->metadata.model, "fixed-test-model");
    EXPECT_EQ(game->metadata.budget.simulations, 24u);
    NeuralMctsPlayer<Geometry> replay(mcts.search, options.model, mcts.node_limit, options.noise);
    check_game(*game, [&](const auto& board, Side side, const Sample& row, Move played) {
        ASSERT_TRUE(replay.choose_move(board, side, {}).move);
        const auto target = replay.root_policy_target();
        ASSERT_TRUE(target);
        EXPECT_EQ(row.policy_simulations, target->simulations);
        for (std::size_t hole = 0; hole < row.policy.size(); ++hole) {
            EXPECT_FLOAT_EQ(row.policy[hole], static_cast<float>(target->probabilities[hole]));
        }
        if (row.ply >= 9) {
            EXPECT_EQ(row.policy[played.hole],
                      *std::max_element(row.policy.begin(), row.policy.end()));
        }
    });
    int turns = 0;
    EXPECT_FALSE(collect_teacher_game(92, opening_seed, options, [&] { return ++turns == 3; }));
    options.mcts.node_limit = 1;
    EXPECT_FALSE(collect_teacher_game(92, opening_seed, options));
}

TEST(TeacherGameTest, MctsTargetsMatchTheTeachersRootVisitsAtEveryPly) {
    const auto game = collect_teacher_game<Geometry>(81, opening_seed, mcts);
    ASSERT_TRUE(game);
    EXPECT_EQ(game->metadata.game_id, 81u);
    EXPECT_EQ(game->metadata.budget.simulations, 24u);
    MctsPlayer<Geometry> teacher(mcts.search);
    check_game(*game, [&](const auto& board, Side side, const Sample& row, Move played) {
        EXPECT_EQ(teacher.choose_move(board, side, {}).move, played);
        const auto target = teacher.root_policy_target();
        ASSERT_TRUE(target);
        EXPECT_EQ(row.policy_simulations, target->simulations);
        for (std::size_t hole = 0; hole < target->probabilities.size(); ++hole) {
            EXPECT_FLOAT_EQ(row.policy[hole], static_cast<float>(target->probabilities[hole]));
        }
    });
}

TEST(TeacherGameTest, AlphaBetaTargetsOnlyItsChosenMoveAndStoresActualResult) {
    const AlphaBetaOptions options{.max_depth = 2, .table_bytes = 0};
    const auto game = collect_teacher_game<Geometry>(82, opening_seed, options);
    ASSERT_TRUE(game);
    EXPECT_EQ(game->metadata.budget.depth, 2u);
    EXPECT_FALSE(game->metadata.budget.simulations);
    AlphaBetaPlayer<Geometry> teacher(options);
    check_game(*game, [&](const auto& board, Side side, const Sample& row, Move played) {
        EXPECT_EQ(teacher.choose_move(board, side, {}).move, played);
        EXPECT_FALSE(row.policy_simulations);
        Sample::Policy expected{};
        expected[played.hole] = 1;
        EXPECT_EQ(row.policy, expected);
    });
}

TEST(TeacherGameTest, VisitSamplingIsReproducibleAndCanDepartFromMostVisited) {
    auto sampled = mcts;
    sampled.sample_visits = true;
    const auto first = collect_teacher_game<Geometry>(83, opening_seed, sampled);
    const auto repeat = collect_teacher_game<Geometry>(84, opening_seed, sampled);
    ASSERT_TRUE(first && repeat);
    ASSERT_EQ(first->samples.size(), repeat->samples.size());
    EXPECT_EQ(first->metadata.opening_group, repeat->metadata.opening_group);
    bool different = false;
    check_game(*first, [&](const auto&, Side, const Sample& row, Move played) {
        const auto& other = repeat->samples.at(row.ply - 4);
        EXPECT_EQ(row.own, other.own);
        EXPECT_EQ(row.opponent, other.opponent);
        EXPECT_EQ(row.policy, other.policy);
        EXPECT_EQ(row.value, other.value);
        const auto best =
            std::max_element(row.policy.begin(), row.policy.end()) - row.policy.begin();
        different |= played.hole != best;
    });
    EXPECT_TRUE(different);
}

TEST(TeacherGameTest, ScheduledSamplingKeepsOriginalTargetsAndPlaysGreedilyAfterCutoff) {
    auto options = mcts;
    options.sample_visits = true;
    options.temperature = {.initial = 3, .greedy_from_ply = 9};
    const auto game = collect_teacher_game<Geometry>(85, opening_seed, options);
    ASSERT_TRUE(game);
    MctsPlayer<Geometry> teacher(options.search);
    check_game(*game, [&](const auto& board, Side side, const Sample& row, Move played) {
        const auto result = teacher.choose_move(board, side, {});
        const auto target = teacher.root_policy_target();
        ASSERT_TRUE(target);
        EXPECT_EQ(row.policy_simulations, target->simulations);
        for (std::size_t hole = 0; hole < row.policy.size(); ++hole)
            EXPECT_FLOAT_EQ(row.policy[hole], static_cast<float>(target->probabilities[hole]));
        if (row.ply >= 9) {
            EXPECT_EQ(played, result.move);
        }
    });
}

TEST(TeacherGameTest, CancellationDuringTheLastDecisionDiscardsAllPendingRewards) {
    bool canceled = false;
    const auto decide = [&](const Board<Geometry>& board, Side) {
        const auto legal = board.legal_moves();
        const Move move{static_cast<std::uint8_t>(std::countr_zero(legal))};
        detail::TeacherDecision<Geometry> decision{move};
        decision.policy[move.hole] = 1;
        canceled = std::has_single_bit(legal);
        return std::optional{decision};
    };
    const auto game = detail::play_teacher_game(GameMetadata<Geometry>{}, opening_seed, decide,
                                                [&] { return canceled; });
    EXPECT_TRUE(canceled);
    EXPECT_FALSE(game);
}

TEST(TeacherGameTest, DiscardsPartialGamesAndFallbacksWithoutSearchEvidence) {
    unsigned checks = 0;
    EXPECT_FALSE(
        collect_teacher_game<Geometry>(0, opening_seed, mcts, [&] { return ++checks > 3; }));
    EXPECT_FALSE(
        collect_teacher_game<Geometry>(0, opening_seed, AlphaBetaOptions{.node_limit = 0}));
    auto no_visits = mcts;
    no_visits.node_limit = 1;
    EXPECT_FALSE(collect_teacher_game<Geometry>(0, opening_seed, no_visits));
    auto solver = mcts;
    solver.search.endgame_empties = 3;
    EXPECT_THROW(collect_teacher_game<Geometry>(0, opening_seed, solver), std::invalid_argument);
}

} // namespace
} // namespace pretahovana::training
