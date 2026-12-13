#include <players/classical/mcts_player.hpp>
#include <search/alphabeta/negamax.hpp>

#include <gtest/gtest.h>

namespace pretahovana {
namespace {
using Geometry = HexGeometry<1>;
using Player = MctsPlayer<Geometry>;

// Replay a legal opening on the seven-hole board. Second now has four possible moves.
Board<Geometry> small_endgame() {
    Board<Geometry> board;
    Side side = Side::first;
    for (const Move move : {Move{0}, Move{3}, Move{1}})
        side = board.play(side, move).value();
    return board;
}

TEST(MctsCorrectnessTest, CanceledEvaluationLeavesOnlyCompletedBackupsInTheRootDistribution) {
    const auto board = small_endgame();
    Player player({.simulation_limit = 10, .seed = 42});
    int requests = 0;
    MctsPolicies<Geometry> policies;
    policies.leaf_value = [&](auto position, const auto&) -> std::optional<double> {
        EXPECT_EQ(position.to_move, Side::first);
        if (++requests == 3)
            return std::nullopt;
        return 0.25;
    };
    player.set_policies(policies);
    const auto result = player.choose_move(board, Side::second, {});

    ASSERT_TRUE(result.mcts);
    const auto& stats = *result.mcts;
    EXPECT_EQ(requests, 3);
    EXPECT_EQ(stats.tree_nodes, 4u); // Root plus all three expansions, including the canceled one.
    EXPECT_EQ(stats.completed_simulations, 2u);
    const auto probabilities = player.root_visit_distribution();
    ASSERT_TRUE(probabilities);
    ASSERT_EQ(stats.root_visits.size(), Geometry::board_size);
    std::uint64_t total = 0;
    for (int hole = 0; hole < Geometry::board_size; ++hole) {
        const auto count = stats.root_visits[hole];
        const bool legal = (board.legal_moves() & (Bitboard{1} << hole)) != 0;
        ASSERT_EQ(count.has_value(), legal);
        total += count.value_or(0);
        EXPECT_DOUBLE_EQ((*probabilities)[hole], count.value_or(0) / 2.0);
    }
    EXPECT_EQ(total, stats.completed_simulations);
}

TEST(MctsCorrectnessTest, FullRetainedSubtreeHasCumulativeVisitsButNoNewBackups) {
    auto opening = small_endgame();
    const auto side = opening.play(Side::second, Move{6}).value(); // Three vacancies remain.
    for (bool replace_evaluator : {false, true}) {
        SCOPED_TRACE(replace_evaluator);
        Player player({.uct_exploration = 1.4, .simulation_limit = 256, .seed = 42});
        auto board = opening;
        const auto first = player.choose_move(board, side, {});
        ASSERT_TRUE(first.move);
        const auto opponent = board.play(side, *first.move).value();
        const Move reply{static_cast<std::uint8_t>(std::countr_zero(board.legal_moves()))};
        const auto next_side = board.play(opponent, reply).value();
        const auto last_hole = std::countr_zero(board.legal_moves());

        if (replace_evaluator) {
            MctsPolicies<Geometry> neutral;
            neutral.leaf_value = [](auto, const auto&) { return 0.0; };
            player.set_policies(neutral);
            EXPECT_FALSE(player.root_visit_distribution());
        }
        // Exactly two nodes fit: the new root and its one terminal child.
        const auto result = player.choose_move(board, next_side, {.node_limit = 2});
        ASSERT_TRUE(result.mcts);
        const auto& stats = *result.mcts;
        EXPECT_EQ(stats.tree_nodes, 2u);
        EXPECT_EQ(stats.reused_nodes, replace_evaluator ? 0u : 2u);
        EXPECT_EQ(stats.completed_simulations, replace_evaluator ? 1u : 0u);
        EXPECT_EQ(stats.root_visits.at(last_hole), stats.completed_simulations);
        const auto probabilities = player.root_visit_distribution();
        ASSERT_TRUE(probabilities);
        EXPECT_DOUBLE_EQ((*probabilities)[last_hole], 1.0);
    }
}

// Check every legal continuation, including terminal positions and both sides to move.
void check_exact_subtree(Player& player, const Board<Geometry>& board, Side side) {
    SCOPED_TRACE(::testing::Message()
                 << "first=" << board.first_stones() << ", second=" << board.second_stones());
    const auto oracle = exhaustive_negamax(board, side);
    const auto result = player.choose_move(board, side, {});
    ASSERT_EQ(result.exact_score, oracle.score);
    EXPECT_EQ(result.move, oracle.move);
    ASSERT_TRUE(result.mcts && result.mcts->endgame);
    EXPECT_EQ(result.mcts->endgame->exact_reward, mcts_reward<Geometry>(oracle.score));
    EXPECT_EQ(result.mcts->completed_simulations, 0u);
    EXPECT_FALSE(player.root_visit_distribution());

    for (std::uint8_t hole = 0; hole < Geometry::board_size; ++hole) {
        auto child = board;
        if (const auto opponent = child.play(side, Move{hole}))
            check_exact_subtree(player, child, *opponent);
    }
}

TEST(MctsCorrectnessTest, ExactShortcutMatchesNegamaxOnEveryContinuationOfASmallEndgame) {
    Player player({.simulation_limit = 1, .endgame_empties = 4});
    check_exact_subtree(player, small_endgame(), Side::second);
}
} // namespace
} // namespace pretahovana
