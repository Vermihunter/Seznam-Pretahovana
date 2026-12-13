#include <search/mcts/mcts_search.hpp>
#include <search/mcts/mcts_tree.hpp>
#include <search/mcts/uniform_random_policy.hpp>

#include <gtest/gtest.h>

namespace pretahovana {
namespace {
using Geometry = HexGeometry<1>;
constexpr auto keep_going = [] { return false; };
constexpr auto unlimited = std::numeric_limits<std::uint64_t>::max();

// Three empty holes give a small tree we can explore completely.
MctsTree<Geometry> explored_tree() {
    MctsTree<Geometry> tree;
    const auto board = Board<Geometry>::from_stones(Geometry::valid_cell_mask ^ 7, 0).value();
    tree.prepare(board, Side::first, unlimited, keep_going);
    std::mt19937 rng(31);
    for (int i = 0; i < 150; ++i) {
        run_mcts_iteration(tree.nodes, 0, 1.0, rng, UniformRandomPolicy{rng}, keep_going);
    }
    return tree;
}

TEST(MctsTreeTest, RetainsOnlyTheMatchingReplyAndItsDescendants) {
    auto tree = explored_tree();
    const auto played = tree.nodes.front().children.front();
    const auto reply = tree.nodes[tree.nodes[played].children.front()];
    ASSERT_EQ(reply.children.size(), 1u);
    const auto leaf = tree.nodes[reply.children.front()];
    ASSERT_GT(leaf.visits, 0u);
    ASSERT_NE(leaf.value_sum, 0.0);

    EXPECT_EQ(tree.prepare(reply.board, reply.to_move, unlimited, keep_going), 2u);
    ASSERT_EQ(tree.nodes.size(), 2u);
    const auto& root = tree.nodes[0];
    EXPECT_EQ(root.id, 0u);
    EXPECT_FALSE(root.incoming_move);
    EXPECT_EQ(root.children, (std::vector<MctsNodeId>{1}));
    EXPECT_EQ(root.visits, reply.visits);
    EXPECT_EQ(root.value_sum, reply.value_sum);
    EXPECT_EQ(root.unexpanded_moves, reply.unexpanded_moves);
    EXPECT_EQ(tree.nodes[1].id, 1u);
    EXPECT_EQ(tree.nodes[1].incoming_move, leaf.incoming_move);
    EXPECT_EQ(tree.nodes[1].visits, leaf.visits);
    EXPECT_EQ(tree.nodes[1].value_sum, leaf.value_sum);
    EXPECT_EQ(tree.max_depth, 1);
}

TEST(MctsTreeTest, RejectsDifferentColorsOrTurnEvenWithMatchingOccupancy) {
    for (bool change_side : {false, true}) {
        auto tree = explored_tree();
        const auto child = tree.nodes[tree.nodes.front().children.front()];
        const auto board = change_side ? child.board
                                       : Board<Geometry>::from_stones(child.board.second_stones(),
                                                                      child.board.first_stones())
                                             .value();
        const auto side = change_side ? Side::first : child.to_move;
        EXPECT_EQ(tree.prepare(board, side, unlimited, keep_going), 0u);
        ASSERT_EQ(tree.nodes.size(), 1u);
        EXPECT_EQ(tree.nodes[0].visits, 0u);
        EXPECT_EQ(tree.nodes[0].board.first_stones(), board.first_stones());
        EXPECT_EQ(tree.nodes[0].to_move, side);
    }
}

TEST(MctsTreeTest, OversizeOrInterruptedReuseStartsWithAFreshRoot) {
    for (bool interrupt : {false, true}) {
        auto tree = explored_tree();
        const auto child = tree.nodes[tree.nodes.front().children.front()];
        int checks = 0;
        auto stop = [&] { return interrupt && ++checks >= 3; };
        EXPECT_EQ(tree.prepare(child.board, child.to_move, interrupt ? unlimited : 1, stop), 0u);
        ASSERT_EQ(tree.nodes.size(), 1u);
        EXPECT_TRUE(tree.nodes[0].children.empty());
        EXPECT_EQ(tree.max_depth, 0);
    }
}

TEST(MctsTreeTest, UsesRetainedVisitsWhenTheSubtreeFillsTheNewBudget) {
    auto tree = explored_tree();
    const auto& child = tree.nodes[tree.nodes.front().children.front()];
    ASSERT_EQ(child.children.size(), 2u);
    // Give the higher legal hole more visits so the fallback would pick the other one.
    const Move preferred{std::max(tree.nodes[child.children[0]].incoming_move->hole,
                                  tree.nodes[child.children[1]].incoming_move->hole)};
    for (const auto id : child.children) {
        tree.nodes[id].visits = tree.nodes[id].incoming_move == preferred ? 9 : 1;
    }
    const MctsOptions options{.uct_exploration = 1, .simulation_limit = 10};
    std::mt19937 rng(31);
    const auto result = run_mcts_search(tree, child.board, child.to_move, options,
                                        {.node_limit = 5}, rng, UniformRandomPolicy{rng});
    EXPECT_EQ(result.reused_nodes, 5u);
    EXPECT_EQ(result.completed_simulations, 0u);
    EXPECT_EQ(result.move, preferred);
    EXPECT_EQ(result.visits[preferred.hole], 9u);
}
} // namespace
} // namespace pretahovana
