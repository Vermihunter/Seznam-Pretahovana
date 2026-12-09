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

} // namespace
} // namespace pretahovana
