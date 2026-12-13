#include <search/mcts/mcts_node.hpp>

#include <gtest/gtest.h>

namespace pretahovana {
namespace {

template <class Geometry>
class MctsNodeTest : public testing::Test {};
using Geometries =
    testing::Types<HexGeometry<1>, HexGeometry<2>, CompetitionGeometry, HexGeometry<4>>;
TYPED_TEST_SUITE(MctsNodeTest, Geometries);

TYPED_TEST(MctsNodeTest, RootStartsWithExactlyTheVacantHolesAndUniformPriors) {
    const auto board = Board<TypeParam>::from_stones(1, 2).value();
    const MctsNode<TypeParam> root(0, board, Side::second);

    EXPECT_EQ(root.board.first_stones(), 1u);
    EXPECT_EQ(root.board.second_stones(), 2u);
    EXPECT_EQ(root.to_move, Side::second);
    EXPECT_FALSE(root.incoming_move);
    EXPECT_TRUE(root.children.empty());
    EXPECT_EQ(root.unexpanded_moves, TypeParam::valid_cell_mask & ~Bitboard{3});
    EXPECT_EQ(root.visits, 0u);
    EXPECT_EQ(root.value_sum, 0.0);
    EXPECT_EQ(root.mean_value(), 0.0);
    for (int hole = 0; hole < TypeParam::board_size; ++hole) {
        const double expected = hole < 2 ? 0.0 : 1.0 / (TypeParam::board_size - 2);
        EXPECT_DOUBLE_EQ(root.action_prior(Move{static_cast<std::uint8_t>(hole)}), expected);
    }
}

TYPED_TEST(MctsNodeTest, TerminalPositionHasNoUnexpandedMovesOrActionPriors) {
    const auto full = Board<TypeParam>::from_stones(TypeParam::valid_cell_mask, 0).value();
    const MctsNode<TypeParam> leaf(1, full, Side::first, Move{0});

    EXPECT_EQ(leaf.unexpanded_moves, 0u);
    EXPECT_DOUBLE_EQ(leaf.action_prior(Move{0}), 0.0);
    EXPECT_DOUBLE_EQ(leaf.action_prior(Move{255}), 0.0);
}

TEST(MctsTreeLinksTest, LinksAndNodeReferencesSurvivePoolGrowth) {
    MctsNodePool<> tree;
    tree.emplace_back(0, Board<>{}, Side::first);
    const Move move{3};
    auto next = tree.front().board;
    const auto next_side = next.play(Side::first, move).value();
    const MctsNodeId child_id = tree.size();
    tree.front().children.push_back(child_id);
    tree.front().unexpanded_moves &= ~(Bitboard{1} << move.hole);
    const auto* original_root = &tree.front();
    tree.emplace_back(child_id, next, next_side, move);
    const auto* original_child = &tree.back();
    for (int i = 0; i < 1024; ++i)
        tree.emplace_back(tree.size(), next, next_side, move);
    ASSERT_EQ(&tree.front(), original_root);
    ASSERT_EQ(&tree.at(child_id), original_child);

    const auto& parent = tree.front();
    auto& child = tree.at(parent.children.front());
    EXPECT_EQ(child.id, child_id);
    EXPECT_EQ(child.incoming_move, move);
    EXPECT_EQ(child.to_move, Side::second);
    EXPECT_DOUBLE_EQ(parent.action_prior(move), 1.0 / CompetitionGeometry::board_size);
    child.value_sum = -1.5;
    child.visits = 3;
    EXPECT_DOUBLE_EQ(child.mean_value(), -0.5);
    EXPECT_EQ(parent.visits, 0u);
}

} // namespace
} // namespace pretahovana
