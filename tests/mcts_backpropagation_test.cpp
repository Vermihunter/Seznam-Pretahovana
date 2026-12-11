#include <core/mcts_backpropagation.hpp>
#include <core/mcts_expansion.hpp>
#include <core/mcts_selection.hpp>
#include <gtest/gtest.h>

#include <array>
#include <limits>

namespace pretahovana {
namespace {
using Geometry = HexGeometry<1>;

TEST(MctsBackpropagationTest, UpdatesOnlyTheSelectedPathAndAlternatesPerspective) {
    const auto board = Board<Geometry>::from_stones(Geometry::valid_cell_mask ^ 3, 0).value();
    std::vector<MctsNode<Geometry>> tree{{0, board, Side::first}};
    std::mt19937 rng(43);
    const auto child = expand_mcts_node(tree, 0, rng).value();
    const auto sibling = expand_mcts_node(tree, 0, rng).value();
    const auto leaf = expand_mcts_node(tree, child, rng).value();

    const auto path = select_mcts_path(tree, 0, 0.0);
    ASSERT_EQ(path, (std::vector<MctsNodeId>{0, child, leaf}));
    backpropagate(tree, path, 0.75);
    EXPECT_EQ(tree[leaf].visits, 1u);
    EXPECT_DOUBLE_EQ(tree[leaf].value_sum, 0.75);
    EXPECT_EQ(tree[child].visits, 1u);
    EXPECT_DOUBLE_EQ(tree[child].value_sum, -0.75);
    EXPECT_EQ(tree[0].visits, 1u);
    EXPECT_DOUBLE_EQ(tree[0].value_sum, 0.75);

    // A second simulation ends one level earlier with a loss for the child.
    backpropagate(tree, std::array{MctsNodeId{0}, child}, -0.5);
    EXPECT_EQ(tree[child].visits, 2u);
    EXPECT_DOUBLE_EQ(tree[child].value_sum, -1.25);
    EXPECT_EQ(tree[0].visits, 2u);
    EXPECT_DOUBLE_EQ(tree[0].value_sum, 1.25);
    EXPECT_EQ(tree[leaf].visits, 1u);
    EXPECT_DOUBLE_EQ(tree[leaf].value_sum, 0.75);
    EXPECT_EQ(tree[sibling].visits, 0u);
    EXPECT_DOUBLE_EQ(tree[sibling].value_sum, 0.0);
}

TEST(MctsBackpropagationTest, CountsAZeroRewardButSkipsACanceledSimulation) {
    std::vector<MctsNode<Geometry>> tree{{0, Board<Geometry>{}, Side::second}};
    const std::array path{MctsNodeId{0}};
    backpropagate(tree, path, 0.0);
    EXPECT_EQ(tree[0].visits, 1u);
    backpropagate(tree, path, std::nullopt);
    EXPECT_EQ(tree[0].visits, 1u);
    EXPECT_DOUBLE_EQ(tree[0].value_sum, 0.0);
}

TEST(MctsBackpropagationTest, RejectsInvalidRewardsBeforeChangingStatistics) {
    std::vector<MctsNode<Geometry>> tree{{0, Board<Geometry>{}, Side::first}};
    const std::array path{MctsNodeId{0}};
    for (double invalid : {std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity(),
                           -std::numeric_limits<double>::infinity(), -1.01, 1.01}) {
        EXPECT_THROW(backpropagate(tree, path, invalid), std::invalid_argument);
    }
    EXPECT_EQ(tree[0].visits, 0u);
    EXPECT_DOUBLE_EQ(tree[0].value_sum, 0.0);
}

TEST(MctsBackpropagationTest, InvalidNodeIdLeavesTheRestOfThePathUntouched) {
    std::vector<MctsNode<Geometry>> tree{{0, Board<Geometry>{}, Side::first}};
    const std::array path{MctsNodeId{42}, MctsNodeId{0}};
    EXPECT_THROW(backpropagate(tree, path, 1.0), std::out_of_range);
    EXPECT_EQ(tree[0].visits, 0u);
    EXPECT_DOUBLE_EQ(tree[0].value_sum, 0.0);
}

} // namespace
} // namespace pretahovana
