#include <core/board.hpp>
#include <gtest/gtest.h>

#include <initializer_list>

namespace pretahovana {
namespace {

constexpr Bitboard stones(std::initializer_list<int> holes) {
    Bitboard mask = 0;
    for (int hole : holes) {
        mask |= Bitboard{1} << hole;
    }
    return mask;
}

TEST(CapturesTest, TwoFriendlyNeighboursAreInsufficientAtCorner) {
    const auto board = Board<>::from_stones(stones({4}), stones({0})).value();
    EXPECT_EQ(board.captures(Side::first, Move{1}), 0u);
}

TEST(CapturesTest, ThirdNeighbourIncludingPlacementCapturesCornerForSecond) {
    const auto board = Board<>::from_stones(stones({0}), stones({4, 5})).value();
    EXPECT_EQ(board.captures(Side::second, Move{1}), stones({0}));
}

TEST(CapturesTest, FlipsBothAdjacentEnemiesButLeavesSurroundedDistantEnemyAlone) {
    const auto first = stones({1, 4, 5, 6, 7});
    const auto second = stones({0, 11, 12});
    const auto board = Board<>::from_stones(first, second).value();
    EXPECT_EQ(board.captures(Side::first, Move{18}), stones({11, 12}));
    EXPECT_EQ(board.first_stones(), first);
    EXPECT_EQ(board.second_stones(), second);
}

TEST(CapturesTest, CapturedStoneCannotHelpCaptureAnotherCandidate) {
    const auto board = Board<>::from_stones(stones({5, 6}), stones({11, 12})).value();
    // Hole 12 would have three friendly neighbours only after hole 11 flips.
    EXPECT_EQ(board.captures(Side::first, Move{18}), stones({11}));
}

TEST(CapturesTest, IllegalPlacementReturnsNoCaptures) {
    const auto board = Board<>::from_stones(stones({1, 4, 5}), stones({0})).value();
    EXPECT_EQ(board.captures(Side::first, Move{1}), 0u);
    EXPECT_EQ(board.captures(Side::first, Move{255}), 0u);
}

TEST(CapturesTest, SeveralPlacementsThreatenTheSameStoneWithoutChaining) {
    const auto board = Board<>::from_stones(stones({5, 6}), stones({11, 12})).value();
    // Both 10 and 18 can flip 11. Flipping 11 cannot help flip 12 on that turn.
    EXPECT_EQ(board.captures(Side::first, Move{10}), stones({11}));
    EXPECT_EQ(board.captures(Side::first, Move{18}), stones({11}));
    EXPECT_EQ(board.vulnerable_stones(Side::second), stones({11}));
}

TEST(CapturesTest, CapturePlacementsAndVulnerableStonesMatchEverySmallBoardMove) {
    using Geometry = HexGeometry<1>;
    for (Bitboard first = 0; first <= Geometry::valid_cell_mask; ++first) {
        for (Bitboard second = 0; second <= Geometry::valid_cell_mask; ++second) {
            const auto board = Board<Geometry>::from_stones(first, second);
            if (!board) continue;
            for (Side side : {Side::first, Side::second}) {
                Bitboard placements = 0;
                Bitboard threatened = 0;
                for (std::uint8_t hole = 0; hole < Geometry::board_size; ++hole) {
                    const Bitboard flips = board->captures(side, Move{hole});
                    if (flips) placements |= Bitboard{1} << hole;
                    threatened |= flips;
                }
                const Side defender = side == Side::first ? Side::second : Side::first;
                ASSERT_EQ(board->capturing_moves(side), placements);
                ASSERT_EQ(board->vulnerable_stones(defender), threatened);
            }
        }
    }
}

} // namespace
} // namespace pretahovana
