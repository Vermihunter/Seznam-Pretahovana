#include <core/board/board.hpp>

#include <gtest/gtest.h>

#include <bit>

namespace pretahovana {
namespace {

TEST(MoveExecutionTest, AlternatesSidesAndPreservesStoneOwnership) {
    Board board;
    const auto next = board.play(Side::first, Move{0});
    ASSERT_EQ(next, Side::second);
    EXPECT_EQ(board.occupancy(), 1u);
    EXPECT_EQ(board.play_unchecked(*next, Move{1}), Side::first);
    EXPECT_EQ(board.first_stones(), 1u);
    EXPECT_EQ(board.second_stones(), 2u);
}

TEST(MoveExecutionTest, TransfersSimultaneousCapturesAndAddsExactlyOneStone) {
    constexpr Bitboard attackers = (Bitboard{1} << 5) | (Bitboard{1} << 6) | (Bitboard{1} << 7);
    constexpr Bitboard targets = (Bitboard{1} << 11) | (Bitboard{1} << 12);
    constexpr Bitboard survivor = Bitboard{1};
    for (Side side : {Side::first, Side::second}) {
        const bool first = side == Side::first;
        const Bitboard defenders = targets | survivor;
        auto board =
            Board<>::from_stones(first ? attackers : defenders, first ? defenders : attackers)
                .value();
        const int before = std::popcount(board.occupancy());
        ASSERT_EQ(board.play(side, Move{18}), first ? Side::second : Side::first);
        const Bitboard result = attackers | targets | (Bitboard{1} << 18);
        EXPECT_EQ(board.first_stones(), first ? result : survivor);
        EXPECT_EQ(board.second_stones(), first ? survivor : result);
        EXPECT_EQ(std::popcount(board.occupancy()), before + 1);
    }
}

TEST(MoveExecutionTest, InvalidMovesLeaveBothPlayersStonesUnchanged) {
    auto board = Board<HexGeometry<1>>::from_stones(1, 2).value();
    for (Move move : {Move{0}, Move{1}, Move{7}, Move{255}}) {
        EXPECT_FALSE(board.play(Side::second, move));
        EXPECT_EQ(board.first_stones(), 1u);
        EXPECT_EQ(board.second_stones(), 2u);
    }
}

} // namespace
} // namespace pretahovana
