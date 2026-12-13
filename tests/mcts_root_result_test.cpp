#include <search/mcts/mcts_root_result.hpp>

#include <gtest/gtest.h>

namespace pretahovana {
namespace {

using Geometry = HexGeometry<1>;
using Tree = MctsNodePool<Geometry>;

void add_child(Tree& tree, Move move, std::uint64_t visits) {
    auto board = tree.front().board;
    const auto next = board.play(tree.front().to_move, move).value();
    const auto id = tree.size();
    tree.emplace_back(id, board, next, move);
    tree.back().visits = visits;
    tree.front().children.push_back(id);
}

TEST(MctsRootResultTest, ChoosesMostVisitedMoveAndReportsCountsByHole) {
    Tree tree{{0, Board<Geometry>::from_stones(1, 2).value(), Side::first}};
    add_child(tree, Move{6}, 4);
    add_child(tree, Move{2}, 2);

    const auto result = mcts_root_result(tree, 0);
    EXPECT_EQ(result.move, Move{6});
    EXPECT_EQ(result.visits[6], 4u);
    EXPECT_EQ(result.visits[2], 2u);
    EXPECT_EQ(result.visits[3], 0u);
    EXPECT_FALSE(result.visits[0].has_value());
    const auto distribution = result.visit_distribution();
    ASSERT_TRUE(distribution);
    EXPECT_DOUBLE_EQ((*distribution)[6], 2.0 / 3);
    EXPECT_DOUBLE_EQ((*distribution)[2], 1.0 / 3);
    EXPECT_DOUBLE_EQ((*distribution)[3], 0.0);
    EXPECT_DOUBLE_EQ((*distribution)[0], 0.0);
}

TEST(MctsRootResultTest, PolicyTargetCountsCompletedVisitsIndependentlyOfChosenMove) {
    auto root = unvisited_mcts_root(Board<Geometry>::from_stones(1, 2).value());
    EXPECT_FALSE(root.policy_target());
    root.visits[3] = 2;
    root.visits[6] = 6;
    root.move = Move{2}; // A legal action with zero visits.
    const auto target = root.policy_target();
    ASSERT_TRUE(target);
    EXPECT_EQ(target->simulations, 8u);
    EXPECT_EQ(target->probabilities, (std::array<double, 7>{0, 0, 0, 0.25, 0, 0, 0.75}));
}

TEST(MctsRootResultTest, BreaksVisitTiesByLowestHoleRegardlessOfExpansionOrder) {
    Tree tree{{0, Board<Geometry>{}, Side::first}};
    add_child(tree, Move{5}, 3);
    add_child(tree, Move{3}, 3);
    EXPECT_EQ(mcts_root_result(tree, 0).move, Move{3});
}

TEST(MctsRootResultTest, FallsBackToLowestLegalHoleWithNoCompletedVisits) {
    Tree tree{{0, Board<Geometry>::from_stones(1, 2).value(), Side::second}};
    add_child(tree, Move{4}, 0);
    const auto result = mcts_root_result(tree, 0);
    EXPECT_EQ(result.move, Move{2});
    EXPECT_FALSE(result.visit_distribution());
}

TEST(MctsRootResultTest, TerminalRootHasNoMoveOrDistribution) {
    Tree tree{{0, Board<Geometry>::from_stones(Geometry::valid_cell_mask, 0).value(), Side::first}};
    const auto result = mcts_root_result(tree, 0);
    EXPECT_FALSE(result.move);
    EXPECT_FALSE(result.visit_distribution());
    for (const auto& visits : result.visits)
        EXPECT_FALSE(visits.has_value());
}

} // namespace
} // namespace pretahovana
