#include <core/mcts_player.hpp>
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
    for (auto visits : fallback.mcts->root_visits) EXPECT_EQ(visits, 0u);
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
        MctsOptions options{.uct_exploration = 1, .simulation_limit = 25, .seed = 42, .rollout = strategy};
        std::mt19937 rng(options.seed);
        const auto expected = strategy == RolloutStrategy::capture_gain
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

        if (reset) player.reset();
        const auto next = player.choose_move(board, Side::first, {});
        ASSERT_TRUE(next.move);
        ASSERT_TRUE(next.mcts);
        EXPECT_EQ(next.mcts->reused_nodes, reset ? 0u : 2u);
        EXPECT_EQ(next.mcts->tree_nodes, 2u);
        EXPECT_EQ(next.mcts->completed_simulations, 150u);
        EXPECT_EQ(next.mcts->root_visits[next.move->hole], 150u);
    }
}

} // namespace pretahovana
