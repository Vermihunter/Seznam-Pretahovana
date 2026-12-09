#include <core/board.hpp>
#include <gtest/gtest.h>

namespace pretahovana {
namespace {

template<class Geometry>
class BoardTest : public testing::Test {};

using Geometries = testing::Types<HexGeometry<1>, HexGeometry<2>, CompetitionGeometry, HexGeometry<4>>;
TYPED_TEST_SUITE(BoardTest, Geometries);

TYPED_TEST(BoardTest, StartsEmpty) {
    const Board<TypeParam> board;
    EXPECT_EQ(board.first_stones(), 0u);
    EXPECT_EQ(board.second_stones(), 0u);
    EXPECT_EQ(board.occupancy(), 0u);
}

TYPED_TEST(BoardTest, PreservesOwnershipAndCombinesOccupiedHoles) {
    constexpr Bitboard last = Bitboard{1} << (TypeParam::board_size - 1);
    const auto board = Board<TypeParam>::from_stones(1, last);
    ASSERT_TRUE(board);
    EXPECT_EQ(board->first_stones(), 1u);
    EXPECT_EQ(board->second_stones(), last);
    EXPECT_EQ(board->occupancy(), 1 | last);
}

TYPED_TEST(BoardTest, RejectsOverlapAndOffBoardBitsForEitherPlayer) {
    constexpr Bitboard outside = Bitboard{1} << TypeParam::board_size;
    EXPECT_FALSE(Board<TypeParam>::from_stones(3, 2));
    EXPECT_FALSE(Board<TypeParam>::from_stones(outside, 1));
    EXPECT_FALSE(Board<TypeParam>::from_stones(1, outside));
}

TYPED_TEST(BoardTest, EmptyBoardAllowsEveryHole) {
    const Board<TypeParam> board;
    EXPECT_EQ(board.legal_moves(), TypeParam::valid_cell_mask);
}

TYPED_TEST(BoardTest, OnlyVacantHoleIsLegalRegardlessOfOtherStones) {
    constexpr Bitboard alternating = 0x5555555555555555ULL;
    for (int hole = 0; hole < TypeParam::board_size; ++hole) {
        const Bitboard vacant = Bitboard{1} << hole;
        const Bitboard occupied = TypeParam::valid_cell_mask ^ vacant;
        const auto board = Board<TypeParam>::from_stones(occupied & alternating, occupied & ~alternating);
        ASSERT_TRUE(board);
        EXPECT_EQ(board->legal_moves(), vacant) << "hole " << hole;
    }
}

TYPED_TEST(BoardTest, FullBoardHasNoLegalMoves) {
    const auto board = Board<TypeParam>::from_stones(1, TypeParam::valid_cell_mask ^ 1);
    ASSERT_TRUE(board);
    EXPECT_EQ(board->legal_moves(), 0u);
}

} // namespace
} // namespace pretahovana
