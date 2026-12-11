#include <core/mcts_expansion.hpp>
#include <gtest/gtest.h>

namespace pretahovana {
namespace {

TEST(MctsExpansionTest, AddsOneChildPerVacancyInRepeatableSeededOrder) {
    using Geometry = HexGeometry<1>;
    const auto board = Board<Geometry>::from_stones(1, 2).value();
    std::vector<MctsNode<Geometry>> tree{{0, board, Side::first}};
    auto replay = tree;
    std::mt19937 rng(37), replay_rng(37);
    Bitboard remaining = board.legal_moves();
    while (remaining != 0) {
        const auto expected_id = tree.size();
        const auto id = expand_mcts_node(tree, 0, rng);
        ASSERT_EQ(id, expected_id);
        ASSERT_EQ(expand_mcts_node(replay, 0, replay_rng), id);
        const auto& child = tree.at(*id);
        ASSERT_TRUE(child.incoming_move);
        EXPECT_EQ(child.incoming_move, replay.at(*id).incoming_move);
        const Bitboard played = Bitboard{1} << child.incoming_move->hole;
        ASSERT_NE(remaining & played, 0u);
        remaining &= ~played;
        EXPECT_EQ(tree[0].unexpanded_moves, remaining);
        EXPECT_EQ(tree[0].children.back(), *id);
        EXPECT_EQ(child.board.occupancy(), board.occupancy() | played);
        EXPECT_EQ(child.unexpanded_moves, child.board.legal_moves());
        EXPECT_EQ(child.to_move, Side::second);
        EXPECT_DOUBLE_EQ(tree[0].action_prior(*child.incoming_move), 0.2);
    }
    const auto size = tree.size();
    EXPECT_FALSE(expand_mcts_node(tree, 0, rng));
    EXPECT_EQ(tree.size(), size);
    EXPECT_EQ(tree[0].children.size(), size - 1);
    EXPECT_EQ(tree[0].board.occupancy(), board.occupancy());
}

TEST(MctsExpansionTest, ExpandsTheSelectedNonRootNode) {
    using Geometry = HexGeometry<1>;
    std::vector<MctsNode<Geometry>> tree{{0, Board<Geometry>{}, Side::first}};
    std::mt19937 rng(11);
    const auto child = expand_mcts_node(tree, 0, rng).value();
    const auto reply = expand_mcts_node(tree, child, rng).value();
    EXPECT_EQ(tree[0].children, (std::vector<MctsNodeId>{child}));
    EXPECT_EQ(tree[child].children, (std::vector<MctsNodeId>{reply}));
    EXPECT_EQ(tree[reply].to_move, Side::first);
    EXPECT_EQ(std::popcount(tree[reply].board.occupancy()), 2);
}

TEST(MctsExpansionTest, AppliesSimultaneousCapturesAndStopsAtTheTerminalChild) {
    const Bitboard empty = Bitboard{1} << 18;
    const Bitboard targets = (Bitboard{1} << 11) | (Bitboard{1} << 12);
    const auto board = Board<>::from_stones(targets, valid_cell_mask & ~(targets | empty)).value();
    std::vector<MctsNode<>> tree{{0, board, Side::second}};
    std::mt19937 rng(42);
    const auto id = expand_mcts_node(tree, 0, rng).value();
    EXPECT_EQ(tree[id].incoming_move, Move{18});
    EXPECT_EQ(tree[id].to_move, Side::first);
    EXPECT_EQ(tree[id].board.first_stones(), 0u);
    EXPECT_EQ(tree[id].board.second_stones(), valid_cell_mask);
    EXPECT_EQ(tree[0].board.first_stones(), targets);
    EXPECT_FALSE(expand_mcts_node(tree, id, rng));
    EXPECT_TRUE(tree[id].children.empty());
    EXPECT_EQ(tree.size(), 2u);
}

} // namespace
} // namespace pretahovana
