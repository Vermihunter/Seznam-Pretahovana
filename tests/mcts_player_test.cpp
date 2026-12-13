#include <players/classical/mcts_player.hpp>

#include <gtest/gtest.h>

namespace pretahovana {

TEST(MctsPlayerTest, SharesTheConfiguredSeedButKeepsSearchWorkLocalToEachMove) {
    const MctsOptions options{.uct_exploration = 1, .simulation_limit = 10, .seed = 19};
    const Board<HexGeometry<1>> board;
    MctsPlayer<HexGeometry<1>> player(options, 2);
    std::mt19937 rng(options.seed);
    const auto expected = random_move(board.legal_moves(), rng);

    // One expansion fits beside the root. Replaying the same position reproduces that move.
    for (int i = 0; i < 2; ++i) {
        const auto result = player.choose_move(board, Side::first, {});
        EXPECT_EQ(result.move, expected);
        EXPECT_EQ(result.nodes_visited, 2u);
        ASSERT_TRUE(result.mcts);
        EXPECT_EQ(result.mcts->completed_simulations, 1u);
        EXPECT_EQ(result.mcts->max_depth, 1);
        EXPECT_EQ(result.mcts->root_visits.at(expected->hole), 1u);
    }

    // A caller can impose a tighter budget on this turn.
    const auto fallback = player.choose_move(board, Side::first, {.node_limit = 0});
    EXPECT_EQ(fallback.move, Move{0});
    EXPECT_EQ(fallback.nodes_visited, 0u);
    ASSERT_TRUE(fallback.mcts);
    EXPECT_EQ(fallback.mcts->completed_simulations, 0u);
    EXPECT_EQ(fallback.mcts->max_depth, 0);
    for (auto visits : fallback.mcts->root_visits)
        EXPECT_EQ(visits, 0u);
}

TEST(MctsPlayerTest, ReportsTreeDepthAndRootVisitsForTheCurrentPosition) {
    using Geometry = HexGeometry<1>;
    const auto board = Board<Geometry>::from_stones(Geometry::valid_cell_mask ^ 3, 0).value();
    MctsPlayer<Geometry> player({.uct_exploration = 1, .simulation_limit = 5, .seed = 19});
    const auto result = player.choose_move(board, Side::first, {});
    ASSERT_TRUE(result.mcts);
    const auto& stats = *result.mcts;
    EXPECT_EQ(stats.completed_simulations, 5u);
    EXPECT_EQ(stats.max_depth, 2);
    EXPECT_EQ(stats.tree_nodes, result.nodes_visited);
    ASSERT_EQ(stats.root_visits.size(), Geometry::board_size);
    EXPECT_EQ(stats.root_visits[0].value() + stats.root_visits[1].value(), 5u);
    EXPECT_FALSE(stats.root_visits[2].has_value());
}

TEST(MctsPlayerTest, UsesTheConfiguredRolloutPolicyForSearch) {
    const auto board = Board<HexGeometry<1>>::from_stones(1, 2).value();
    for (auto strategy : {RolloutStrategy::uniform_random, RolloutStrategy::capture_gain}) {
        MctsOptions options{
            .uct_exploration = 1, .simulation_limit = 25, .seed = 42, .rollout = strategy};
        std::mt19937 rng(options.seed);
        const auto expected =
            strategy == RolloutStrategy::capture_gain
                ? run_mcts_search(board, Side::first, options, {}, rng, CaptureGainPolicy{rng})
                : run_mcts_search(board, Side::first, options, {}, rng, UniformRandomPolicy{rng});
        MctsPlayer<HexGeometry<1>> player(options);
        const auto result = player.choose_move(board, Side::first, {});
        EXPECT_EQ(result.move, expected.move);
        ASSERT_TRUE(result.mcts);
        EXPECT_TRUE(std::ranges::equal(result.mcts->root_visits, expected.visits));
    }
}

TEST(MctsPlayerTest, ReusesThePlayedReplyWithAFreshSimulationBudgetUnlessReset) {
    using Geometry = HexGeometry<1>;
    const auto opening = Board<Geometry>::from_stones(Geometry::valid_cell_mask ^ 7, 0).value();
    for (bool reset : {false, true}) {
        MctsPlayer<Geometry> player({.uct_exploration = 1, .simulation_limit = 150, .seed = 31});
        const auto first = player.choose_move(opening, Side::first, {});
        ASSERT_TRUE(first.move);
        auto board = opening;
        board.play(Side::first, *first.move).value();
        const Move reply{static_cast<std::uint8_t>(std::countr_zero(board.legal_moves()))};
        board.play(Side::second, reply).value();

        if (reset)
            player.reset();
        const auto next = player.choose_move(board, Side::first, {});
        ASSERT_TRUE(next.move);
        ASSERT_TRUE(next.mcts);
        EXPECT_EQ(next.mcts->reused_nodes, reset ? 0u : 2u);
        EXPECT_EQ(next.mcts->tree_nodes, 2u);
        EXPECT_EQ(next.mcts->completed_simulations, 150u);
        EXPECT_EQ(next.mcts->root_visits[next.move->hole], 150u);
        const auto target = player.root_policy_target();
        ASSERT_TRUE(target);
        EXPECT_DOUBLE_EQ(target->probabilities[next.move->hole], 1.0);
        if (reset)
            EXPECT_EQ(target->simulations, 150u);
        else
            EXPECT_GT(target->simulations, 150u); // Retained visits are also training evidence.
    }
}

TEST(MctsPlayerTest, SolvesSmallEndgamesFromEitherSideAndReportsNormalizedRewards) {
    using Geometry = HexGeometry<1>;
    MctsPlayer<Geometry> player({.simulation_limit = 1, .endgame_empties = 4});
    for (const auto board :
         {Board<Geometry>::from_stones(3, 8).value(), Board<Geometry>::from_stones(9, 18).value(),
          Board<Geometry>::from_stones(12, 97).value()}) {
        for (const auto side : {Side::first, Side::second}) {
            const auto oracle = exhaustive_negamax(board, side);
            const auto result = player.choose_move(board, side, {});
            EXPECT_EQ(result.move, oracle.move);
            EXPECT_EQ(result.exact_score, oracle.score);
            ASSERT_TRUE(result.mcts && result.mcts->endgame);
            EXPECT_EQ(result.mcts->endgame->exact_reward, mcts_reward<Geometry>(oracle.score));
            EXPECT_EQ(result.mcts->endgame->completed_depth, std::popcount(board.legal_moves()));
            EXPECT_EQ(result.mcts->endgame->nodes_visited, result.nodes_visited);
            EXPECT_EQ(result.mcts->tree_nodes, 0u);
            EXPECT_EQ(result.mcts->completed_simulations, 0u);
            for (const auto count : result.mcts->root_visits)
                EXPECT_EQ(count.value_or(0), 0u);
        }
    }

    const auto outside_threshold = player.choose_move(Board<Geometry>{}, Side::first, {});
    ASSERT_TRUE(outside_threshold.mcts);
    EXPECT_FALSE(outside_threshold.mcts->endgame);
    EXPECT_EQ(outside_threshold.mcts->completed_simulations, 1u);
}

TEST(MctsPlayerTest, InterruptedRootSolveUsesTheSharedBudgetAndLeavesTheRewardUnknown) {
    using Geometry = HexGeometry<1>;
    const auto board = Board<Geometry>::from_stones(3, 8).value();
    const MctsOptions options{.simulation_limit = 10, .endgame_empties = 4};
    MctsPlayer<Geometry> player(options);
    const auto solved = player.choose_move(board, Side::second, {});
    ASSERT_TRUE(solved.exact_score);
    const auto cap = solved.nodes_visited - 1;
    MctsPlayer<Geometry> capped(options, cap);
    const auto partial = capped.choose_move(board, Side::second, {});
    ASSERT_TRUE(partial.mcts && partial.mcts->endgame);
    ASSERT_TRUE(partial.move);
    EXPECT_NE(board.legal_moves() & (Bitboard{1} << partial.move->hole), 0u);
    EXPECT_EQ(partial.nodes_visited, cap);
    EXPECT_EQ(partial.completed_depth, 3);
    EXPECT_FALSE(partial.exact_score);
    EXPECT_FALSE(partial.mcts->endgame->exact_reward);

    for (const auto limit : {SearchLimits{.node_limit = 0},
                             SearchLimits{.deadline = std::chrono::steady_clock::now()}}) {
        const auto fallback = capped.choose_move(board, Side::second, limit);
        EXPECT_EQ(fallback.move, Move{2});
        EXPECT_EQ(fallback.nodes_visited, 0u);
        ASSERT_TRUE(fallback.mcts && fallback.mcts->endgame);
        EXPECT_FALSE(fallback.mcts->endgame->exact_reward);
    }
}

} // namespace pretahovana
