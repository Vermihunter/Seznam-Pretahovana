#include <core/game/opening.hpp>
#include <players/classical/alpha_beta_player.hpp>
#include <players/classical/random_player.hpp>

#include <gtest/gtest.h>

namespace pretahovana {
namespace {
using Geometry = HexGeometry<1>;
using SmallBoard = Board<Geometry>;

TEST(AlphaBetaPlayerTest, ReportsCompletedSearchThroughThePlayerInterface) {
    const auto board = SmallBoard::from_stones(3, 24).value();
    AlphaBetaPlayer<Geometry> player({.max_depth = 3});
    IPlayer<Geometry>& strategy = player;
    const auto result = strategy.choose_move(board, Side::first, {});
    EXPECT_EQ(result.move, Move{6});
    EXPECT_EQ(result.completed_depth, 3);
    EXPECT_GT(result.nodes_visited, 0u);
    EXPECT_GT(result.cutoffs, 0u);
}

class PreferLastHole final : public IEvaluator<Geometry> {
    int estimate_for_first(const SmallBoard& board) const override {
        return (board.first_stones() & (Bitboard{1} << 6)) ? 1 : 0;
    }
};

TEST(AlphaBetaPlayerTest, UsesConfiguredEvaluatorAndDepth) {
    AlphaBetaPlayer<Geometry, PreferLastHole> player({.max_depth = 1}, PreferLastHole{});
    const auto result = player.choose_move(SmallBoard{}, Side::first, {});
    EXPECT_EQ(result.move, Move{6});
    EXPECT_EQ(result.completed_depth, 1);
}

TEST(AlphaBetaPlayerTest, UsesTheTighterNodeLimitAndResetsBetweenTurns) {
    AlphaBetaPlayer<Geometry> player({.node_limit = 10});
    EXPECT_EQ(player.choose_move(SmallBoard{}, Side::first, {.node_limit = 3}).nodes_visited, 3u);
    EXPECT_EQ(player.choose_move(SmallBoard{}, Side::first, {}).nodes_visited, 10u);

    const auto expired =
        player.choose_move(SmallBoard{}, Side::first, {std::chrono::steady_clock::now()});
    EXPECT_EQ(expired.move, Move{0});
    EXPECT_EQ(expired.completed_depth, 0);
    EXPECT_EQ(expired.nodes_visited, 0u);
}

TEST(AlphaBetaPlayerTest, SolvesSeededEndgamesAtTheThreshold) {
    constexpr int threshold = 5;
    AlphaBetaPlayer<> player({.max_depth = 1, .endgame_empties = threshold});
    for (unsigned seed = 0; seed < 10; ++seed) {
        SCOPED_TRACE(seed);
        auto board = generate_opening(seed).board;
        Side side = Side::first;
        RandomPlayer<> random(seed);
        while (std::popcount(board.legal_moves()) > threshold + 1) {
            const auto move = random.choose_move(board, side, {}).move.value();
            side = board.play_unchecked(side, move);
        }
        const auto shallow = player.choose_move(board, side, {});
        EXPECT_EQ(shallow.completed_depth, 1);
        EXPECT_FALSE(shallow.exact_score);

        for (int empty = threshold; empty >= threshold - 1; --empty) {
            const auto move = random.choose_move(board, side, {}).move.value();
            side = board.play_unchecked(side, move);
            const auto oracle = exhaustive_negamax(board, side);
            const auto solved = player.choose_move(board, side, {});
            EXPECT_EQ(solved.completed_depth, empty);
            EXPECT_EQ(solved.move, oracle.move);
            EXPECT_EQ(solved.exact_score, oracle.score);
        }
    }
}

TEST(AlphaBetaPlayerTest, InterruptedEndgameRetainsLastCompletedMove) {
    const auto board = SmallBoard::from_stones(3, 24).value();
    AlphaBetaPlayer<Geometry> shallow({.max_depth = 1});
    const auto first = shallow.choose_move(board, Side::first, {});
    EXPECT_EQ(first.completed_depth, 1);
    EXPECT_FALSE(first.exact_score);

    AlphaBetaPlayer<Geometry> solver({.max_depth = 1, .endgame_empties = 3});
    const auto budget = first.nodes_visited + 1;
    const auto interrupted = solver.choose_move(board, Side::first, {.node_limit = budget});
    EXPECT_EQ(interrupted.nodes_visited, budget);
    EXPECT_EQ(interrupted.completed_depth, 1);
    EXPECT_EQ(interrupted.move, first.move);
    EXPECT_FALSE(interrupted.exact_score);
}

TEST(AlphaBetaPlayerTest, ReusesDescendantPositionsUntilTheNextGame) {
    AlphaBetaPlayer<Geometry> player({.max_depth = 7, .reuse_table_between_moves = true});
    SmallBoard board;
    const auto opening = player.choose_move(board, Side::first, {});
    board.play_unchecked(Side::first, opening.move.value());
    const auto reply = exhaustive_negamax(board, Side::second);
    board.play_unchecked(Side::second, reply.move.value());

    const auto oracle = exhaustive_negamax(board, Side::first);
    const auto expired = player.choose_move(board, Side::first, {std::chrono::steady_clock::now()});
    EXPECT_EQ(expired.completed_depth, 0);
    EXPECT_EQ(expired.nodes_visited, 0u);
    const auto warm = player.choose_move(board, Side::first, {});
    player.reset();
    const auto cold = player.choose_move(board, Side::first, {});
    const auto fresh =
        AlphaBetaPlayer<Geometry>({.max_depth = 7}).choose_move(board, Side::first, {});
    EXPECT_EQ(warm.move, oracle.move);
    EXPECT_EQ(warm.exact_score, oracle.score);
    EXPECT_EQ(cold.nodes_visited, fresh.nodes_visited);
    EXPECT_LT(warm.nodes_visited, cold.nodes_visited);
}

TEST(AlphaBetaPlayerTest, CachedMovesRespectTheAbsoluteSideForCustomEvaluators) {
    AlphaBetaPlayer<Geometry, PreferLastHole> player(
        {.max_depth = 4, .table_bytes = 64 * 1024, .reuse_table_between_moves = true});
    const auto board = SmallBoard::from_stones(16, 2).value();
    const auto swapped = SmallBoard::from_stones(2, 16).value();
    player.choose_move(board, Side::first, {});
    // Both roots have identical relative keys. The evaluator specifically rewards
    // the first player's stone on hole 6, so their subtrees cannot share scores.
    EXPECT_EQ(player.choose_move(swapped, Side::second, {}).move, Move{3});
}

TEST(AlphaBetaPlayerTest, InteriorCacheHitCannotChangeTheRootTieBreak) {
    const SmallBoard board;
    const MaterialEvaluator<Geometry> material;
    TranspositionTable table(1024);
    // At depth one all seven moves score +1. An interior search may store any of them.
    table.store({PositionKey::from(board, Side::first), 1, ScoreBound::exact, 1, Move{6}});
    const auto search =
        iterative_deepening(board, Side::first, material, {}, 1, 0, nullptr, &table);
    EXPECT_EQ(search.move, Move{0});
    EXPECT_EQ(search.score, 1);
    EXPECT_EQ(search.principal_variation, (std::vector<Move>{{0}}));
}
} // namespace
} // namespace pretahovana
