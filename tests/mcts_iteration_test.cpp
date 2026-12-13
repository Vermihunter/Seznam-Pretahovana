#include <search/mcts/mcts_iteration.hpp>
#include <search/mcts/uniform_random_policy.hpp>

#include <gtest/gtest.h>

namespace pretahovana {
namespace {
using Geometry = HexGeometry<1>;
using Tree = MctsNodePool<Geometry>;
constexpr auto keep_playing = [] { return false; };

TEST(MctsIterationTest, ExpandsAndBacksUpOneSeededSimulation) {
    const auto board = Board<Geometry>::from_stones(1, 2).value();
    Tree tree{{0, board, Side::first}};
    std::mt19937 rng(31), replay_rng(31);

    // Reproduce the expansion and remaining game independently of the iteration.
    auto final = board;
    const auto first_move = random_move(final.legal_moves(), replay_rng).value();
    Side turn = final.play(Side::first, first_move).value();
    while (!final.is_terminal()) {
        const auto move = random_move(final.legal_moves(), replay_rng).value();
        turn = final.play(turn, move).value();
    }

    ASSERT_EQ(run_mcts_iteration(tree, 0, 1.0, rng, UniformRandomPolicy{rng}, keep_playing),
              MctsIterationResult::completed);
    ASSERT_EQ(tree.size(), 2u);
    EXPECT_EQ(tree[1].incoming_move, first_move);
    EXPECT_EQ(tree[0].visits, 1u);
    EXPECT_EQ(tree[1].visits, 1u);
    const double root_reward = static_cast<double>(final.score(Side::first)) / Geometry::board_size;
    EXPECT_DOUBLE_EQ(tree[0].value_sum, root_reward);
    EXPECT_DOUBLE_EQ(tree[1].value_sum, -root_reward);
    EXPECT_EQ(rng, replay_rng);
}

TEST(MctsIterationTest, TraversesExistingChildrenAndExpandsOneMorePly) {
    const auto board = Board<Geometry>::from_stones(Geometry::valid_cell_mask ^ 3, 0).value();
    Tree tree{{0, board, Side::second}};
    std::mt19937 rng(13);
    for (int i = 0; i < 3; ++i) {
        ASSERT_EQ(run_mcts_iteration(tree, 0, 1.0, rng, UniformRandomPolicy{rng}, keep_playing),
                  MctsIterationResult::completed);
    }
    ASSERT_EQ(tree.size(), 4u);
    EXPECT_EQ(tree[0].visits, 3u);
    EXPECT_EQ(tree[0].children.size(), 2u);
    EXPECT_EQ(tree[1].visits + tree[2].visits, 3u);
    EXPECT_TRUE(tree[3].board.is_terminal());
    EXPECT_EQ(tree[3].visits, 1u);
}

TEST(MctsIterationTest, TerminalRootUsesTheSuppliedRewardWithoutDrawingAMove) {
    const auto full = Board<Geometry>::from_stones(Geometry::valid_cell_mask, 0).value();
    Tree tree{{0, full, Side::second}};
    std::mt19937 rng(9);
    const auto initial_rng = rng;
    auto reward = [](const Board<Geometry>& board, Side side) {
        EXPECT_TRUE(board.is_terminal());
        EXPECT_EQ(side, Side::second);
        return -0.75;
    };
    ASSERT_EQ(run_mcts_iteration(tree, 0, 1.0, rng, UniformRandomPolicy{rng}, keep_playing, reward),
              MctsIterationResult::completed);
    EXPECT_EQ(tree.size(), 1u);
    EXPECT_EQ(tree[0].visits, 1u);
    EXPECT_DOUBLE_EQ(tree[0].value_sum, -0.75);
    EXPECT_EQ(rng, initial_rng);
}

TEST(MctsIterationTest, AbortedSimulationsDoNotCountAsVisits) {
    Tree tree{{0, Board<Geometry>{}, Side::first}};
    std::mt19937 rng(5);
    bool stopped = true;
    auto should_stop = [&] { return stopped; };
    auto cancel_during_rollout = [&](const Board<Geometry>& board, Side) {
        stopped = true;
        return random_move(board.legal_moves(), rng).value();
    };
    const auto initial_rng = rng;
    EXPECT_EQ(run_mcts_iteration(tree, 0, 1.0, rng, cancel_during_rollout, should_stop),
              MctsIterationResult::aborted);
    EXPECT_EQ(tree.size(), 1u);
    EXPECT_EQ(rng, initial_rng);

    stopped = false;
    EXPECT_EQ(run_mcts_iteration(tree, 0, 1.0, rng, cancel_during_rollout, should_stop),
              MctsIterationResult::aborted);
    ASSERT_EQ(tree.size(), 2u);
    for (const auto& node : tree) {
        EXPECT_EQ(node.visits, 0u);
        EXPECT_DOUBLE_EQ(node.value_sum, 0.0);
    }
}

TEST(MctsIterationTest, CancellationDuringScoringDiscardsEvenACompletedReward) {
    const auto full = Board<Geometry>::from_stones(Geometry::valid_cell_mask, 0).value();
    Tree tree{{0, full, Side::first}};
    std::mt19937 rng(5);
    bool stopped = false;
    auto cancel_during_scoring = [&](const Board<Geometry>&, Side) {
        stopped = true;
        return 1.0;
    };
    EXPECT_EQ(run_mcts_iteration(
                  tree, 0, 1.0, rng, UniformRandomPolicy{rng}, [&] { return stopped; },
                  cancel_during_scoring),
              MctsIterationResult::aborted);
    EXPECT_EQ(tree[0].visits, 0u);
    EXPECT_DOUBLE_EQ(tree[0].value_sum, 0.0);
}

} // namespace
} // namespace pretahovana
