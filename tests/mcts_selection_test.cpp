#include <core/mcts_selection.hpp>
#include <gtest/gtest.h>

namespace pretahovana {
namespace {
using Geometry = HexGeometry<1>;
using Tree = std::vector<MctsNode<Geometry>>;
using Path = std::vector<MctsNodeId>;

Tree make_tree(Bitboard vacant) {
    auto board = Board<Geometry>::from_stones(Geometry::valid_cell_mask ^ vacant, 0).value();
    return {MctsNode<Geometry>(0, board, Side::first)};
}

// Describe a legal edge in a hand-built tree, with statistics from the child's viewpoint.
MctsNodeId add_child(Tree& tree, MctsNodeId parent_id, Move move, std::uint64_t visits, double value_sum) {
    auto& parent = tree.at(parent_id);
    auto board = parent.board;
    const auto side = board.play(parent.to_move, move).value();
    const auto id = tree.size();
    parent.children.push_back(id);
    parent.unexpanded_moves &= ~(Bitboard{1} << move.hole);
    auto& child = tree.emplace_back(id, board, side, move);
    child.visits = visits;
    child.value_sum = value_sum;
    return id;
}

TEST(MctsSelectionTest, ReturnsTheWholePathAndUsesTheMoversPerspectiveAtBothPlies) {
    auto tree = make_tree(0b111);
    tree[0].visits = 12;
    add_child(tree, 0, Move{0}, 4, 2.0);
    const auto best = add_child(tree, 0, Move{1}, 4, -2.0);
    add_child(tree, 0, Move{2}, 4, 0.0);
    add_child(tree, best, Move{0}, 2, 1.0);
    const auto reply = add_child(tree, best, Move{2}, 2, -1.0);

    EXPECT_EQ(select_mcts_path(tree, 0, 0.0), (Path{0, best, reply}));
    EXPECT_EQ(select_mcts_path(tree, best, 0.0), (Path{best, reply}));
}

TEST(MctsSelectionTest, StopsAtAPartiallyExpandedNodeOrTerminalNode) {
    auto tree = make_tree(0b11);
    const auto child = add_child(tree, 0, Move{0}, 0, 0.0);
    const auto terminal = add_child(tree, child, Move{1}, 0, 0.0);
    EXPECT_EQ(select_mcts_path(tree, 0, 1.0), Path{0});
    EXPECT_EQ(select_mcts_path(tree, child, 1.0), (Path{child, terminal}));
}

TEST(MctsSelectionTest, UsesTheConfiguredExplorationBonus) {
    auto tree = make_tree(0b11);
    tree[0].visits = 10;
    const auto proven = add_child(tree, 0, Move{0}, 9, -4.5);
    const auto less_visited = add_child(tree, 0, Move{1}, 1, 0.0);
    EXPECT_EQ(select_mcts_path(tree, 0, 0.0), (Path{0, proven}));
    EXPECT_EQ(select_mcts_path(tree, 0, 2.0), (Path{0, less_visited}));
}

TEST(MctsSelectionTest, TiedChildrenKeepTheirExpansionOrder) {
    auto tree = make_tree(0b11);
    const auto first = add_child(tree, 0, Move{1}, 0, 0.0);
    add_child(tree, 0, Move{0}, 0, 0.0);
    EXPECT_EQ(select_mcts_path(tree, 0, 1.0), (Path{0, first}));
}

TEST(MctsSelectionTest, SkipsAnIllegalIncomingMoveEvenIfItsChildIsUnvisited) {
    auto tree = make_tree(1);
    tree.emplace_back(1, tree[0].board, Side::second, Move{6}); // Hole 6 is occupied.
    tree[0].children.push_back(1);
    const auto legal = add_child(tree, 0, Move{0}, 1, 0.0);
    EXPECT_EQ(select_mcts_path(tree, 0, 1.0), (Path{0, legal}));
}

TEST(MctsSelectionTest, ReportsAnInconsistentFullyExpandedNodeWithNoChildren) {
    auto tree = make_tree(1);
    tree[0].unexpanded_moves = 0;
    EXPECT_THROW(select_mcts_path(tree, 0, 1.0), std::logic_error);
}

} // namespace
} // namespace pretahovana
