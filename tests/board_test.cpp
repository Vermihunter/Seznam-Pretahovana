#include <core/board/board.hpp>
#include <evaluation/features/stability.hpp>

#include <gtest/gtest.h>

namespace pretahovana {
namespace {

template <class Geometry>
class BoardTest : public testing::Test {};

using Geometries =
    testing::Types<HexGeometry<1>, HexGeometry<2>, CompetitionGeometry, HexGeometry<4>>;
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
        const auto board =
            Board<TypeParam>::from_stones(occupied & alternating, occupied & ~alternating);
        ASSERT_TRUE(board);
        EXPECT_EQ(board->legal_moves(), vacant) << "hole " << hole;
    }
}

TYPED_TEST(BoardTest, FullBoardHasNoLegalMoves) {
    const auto board = Board<TypeParam>::from_stones(1, TypeParam::valid_cell_mask ^ 1);
    ASSERT_TRUE(board);
    EXPECT_EQ(board->legal_moves(), 0u);
}

TYPED_TEST(BoardTest, OneVacancyExcludesOnlyItsNeighboursFromPermanentStones) {
    constexpr Bitboard alternating = 0x5555555555555555ULL;
    for (int hole = 0; hole < TypeParam::board_size; ++hole) {
        SCOPED_TRACE(hole);
        const Bitboard occupied = TypeParam::valid_cell_mask ^ (Bitboard{1} << hole);
        const auto board =
            Board<TypeParam>::from_stones(occupied & alternating, occupied & ~alternating).value();
        const Bitboard adjacent = TypeParam::neighbour_masks[hole];
        EXPECT_EQ(permanent_stones(board, Side::first), board.first_stones() & ~adjacent);
        EXPECT_EQ(permanent_stones(board, Side::second), board.second_stones() & ~adjacent);
    }
}

TYPED_TEST(BoardTest, FillingTheLastNeighbourMakesACornerPermanent) {
    constexpr Bitboard corner = 1;
    constexpr Bitboard neighbours = TypeParam::neighbour_masks[0];
    const int last = std::countr_zero(neighbours);
    const Bitboard other_neighbours = neighbours ^ (Bitboard{1} << last);
    // The corner has mixed-colour neighbours. The final placement cannot flip it.
    auto board = Board<TypeParam>::from_stones(corner | other_neighbours, 0).value();
    EXPECT_EQ(permanent_stones(board, Side::first), 0u);
    ASSERT_TRUE(board.play(Side::second, Move{static_cast<std::uint8_t>(last)}));
    EXPECT_EQ(permanent_stones(board, Side::first), corner);
    EXPECT_EQ(permanent_stones(board, Side::second), 0u);
}

TYPED_TEST(BoardTest, EmptyBoardHasZeroScoreAndIsNotTerminal) {
    const Board<TypeParam> board;
    EXPECT_FALSE(board.is_terminal());
    for (Side side : {Side::first, Side::second}) {
        EXPECT_EQ(board.stone_count(side), 0);
        EXPECT_EQ(board.score(side), 0);
    }
}

TYPED_TEST(BoardTest, FinalPlacementUpdatesTerminalStateAndBothScores) {
    // Hole 0 is vacant. First owns all but one of the occupied cells.
    auto board = Board<TypeParam>::from_stones(TypeParam::valid_cell_mask ^ 3, 2).value();
    EXPECT_FALSE(board.is_terminal());
    EXPECT_EQ(board.stone_count(Side::first), TypeParam::board_size - 2);
    EXPECT_EQ(board.stone_count(Side::second), 1);
    EXPECT_EQ(board.score(Side::first), TypeParam::board_size - 3);
    EXPECT_EQ(board.score(Side::second), 3 - TypeParam::board_size);

    ASSERT_TRUE(board.play(Side::second, Move{0}));
    EXPECT_TRUE(board.is_terminal());
    EXPECT_EQ(board.stone_count(Side::first), TypeParam::board_size - 2);
    EXPECT_EQ(board.stone_count(Side::second), 2);
    EXPECT_EQ(board.score(Side::first), TypeParam::board_size - 4);
    EXPECT_EQ(board.score(Side::second), 4 - TypeParam::board_size);
}

} // namespace
} // namespace pretahovana
