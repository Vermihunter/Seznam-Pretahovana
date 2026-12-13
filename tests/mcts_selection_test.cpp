#include <search/mcts/mcts_selection.hpp>

#include <gtest/gtest.h>

#include <limits>

namespace pretahovana {
namespace {
using Geometry = HexGeometry<1>;
using Tree = MctsNodePool<Geometry>;
using Path = std::vector<MctsNodeId>;

Tree make_tree(Bitboard vacant) {
    auto board = Board<Geometry>::from_stones(Geometry::valid_cell_mask ^ vacant, 0).value();
    return {MctsNode<Geometry>(0, board, Side::first)};
}

// Describe a legal edge in a hand-built tree, with statistics from the child's viewpoint.
MctsNodeId add_child(Tree& tree, MctsNodeId parent_id, Move move, std::uint64_t visits,
                     double value_sum) {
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

TEST(PuctSelectionTest, ScoresFromParentPerspectiveAndScalesBonusByVisits) {
    auto tree = make_tree(0b11);
    const auto id = add_child(tree, 0, Move{0}, 3, 1.5);
    // Q = -0.5. Bonus = 2 * 0.25 * sqrt(16) / (1 + 3) = 0.5.
    EXPECT_DOUBLE_EQ(puct_score(16, tree[id], 2.0, 0.25), 0.0);
    EXPECT_DOUBLE_EQ(puct_score(16, tree[id], 0.0, 0.25), -0.5);
    tree[id].visits = 0;
    tree[id].value_sum = 0;
    EXPECT_DOUBLE_EQ(puct_score(0, tree[id], 2.0, 0.25), 0.5);
    EXPECT_DOUBLE_EQ(puct_score(0, tree[id], 2.0, 0.0), 0.0);
}

TEST(PuctSelectionTest, UsesPriorsAtZeroVisitsAndKeepsExpansionOrderForTies) {
    auto tree = make_tree(0b101);
    const auto first = add_child(tree, 0, Move{2}, 0, 0.0);
    const auto preferred = add_child(tree, 0, Move{0}, 0, 0.0);
    using Policies = MctsPolicies<Geometry>;
    Policies::Priors priors{};
    priors[0] = 1.0;
    auto policy = Policies::puct([&](auto) { return priors; });

    Path path;
    select_mcts_path(tree, 0, 1.0, path, policy);
    EXPECT_EQ(path, (Path{0, preferred}));
    priors[0] = priors[2] = 0.5;
    select_mcts_path(tree, 0, 1.0, path, policy);
    EXPECT_EQ(path, (Path{0, first}));
}

TEST(PuctSelectionTest, NegatesTheChildMeanAtEachPly) {
    auto tree = make_tree(0b111);
    tree[0].visits = 12;
    add_child(tree, 0, Move{0}, 4, 2.0);
    const auto best = add_child(tree, 0, Move{1}, 4, -2.0);
    add_child(tree, 0, Move{2}, 4, 0.0);
    add_child(tree, best, Move{0}, 2, 1.0);
    const auto reply = add_child(tree, best, Move{2}, 2, -1.0);

    Path path;
    select_mcts_path(tree, 0, 1.0, path, MctsPolicies<Geometry>::puct());
    EXPECT_EQ(path, (Path{0, best, reply}));
}

TEST(PuctSelectionTest, ReplacesMalformedPriorsWithUniformMassAcrossLegalHoles) {
    auto tree = make_tree(0b101);
    const auto child = add_child(tree, 0, Move{2}, 0, 0.0);
    using Policies = MctsPolicies<Geometry>;
    Policies::Priors priors{};
    const auto policy = Policies::puct([&](auto) { return priors; });
    const auto expect_uniform = [&] {
        const auto distribution = policy.priors_for_selection(tree[0]);
        EXPECT_DOUBLE_EQ(policy.selection_score(tree[0], tree[child], Move{2}, 1.0, distribution),
                         0.5);
    };

    expect_uniform(); // No probability mass.
    priors[0] = 0.9;
    expect_uniform(); // Legal probabilities do not sum to one.
    priors[1] = 0.1;
    expect_uniform(); // Unit mass includes an occupied hole.
    priors[1] = 0;
    priors[0] = std::numeric_limits<double>::quiet_NaN();
    expect_uniform();
}

} // namespace
} // namespace pretahovana
