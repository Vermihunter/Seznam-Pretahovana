#include <search/alphabeta/negamax.hpp>

#include <gtest/gtest.h>

namespace pretahovana {
namespace {

using SmallBoard = Board<HexGeometry<1>>;

TEST(ExhaustiveNegamaxTest, UsesTheOpponentsBestReply) {
    // First owns 0,1 and second owns 3,4. The empty holes are 2,5,6.
    // After 2, the two replies leave first with margins +7 or +3.
    // After 5, they leave +5 or +3. After 6, both leave +5.
    const auto board = SmallBoard::from_stones(0b0000011, 0b0011000).value();
    const auto result = exhaustive_negamax(board, Side::first);
    EXPECT_EQ(result.score, 5);
    EXPECT_EQ(result.move, Move{6});

    const auto swapped =
        SmallBoard::from_stones(board.second_stones(), board.first_stones()).value();
    const auto second = exhaustive_negamax(swapped, Side::second);
    EXPECT_EQ(second.score, result.score);
    EXPECT_EQ(second.move, result.move);
}

TEST(ExhaustiveNegamaxTest, ReturnsTheForcedMoveEvenWhenItLoses) {
    const auto board = SmallBoard::from_stones(0, 0b1111110).value();
    const auto result = exhaustive_negamax(board, Side::first);
    EXPECT_EQ(result.move, Move{0});
    EXPECT_EQ(result.score, -5);
}

TEST(ExhaustiveNegamaxTest, TerminalScoreUsesTheRequestedPerspective) {
    const auto board = Board<>::from_stones(valid_cell_mask ^ 1, 1).value();
    const auto first = exhaustive_negamax(board, Side::first);
    const auto second = exhaustive_negamax(board, Side::second);
    EXPECT_FALSE(first.move);
    EXPECT_FALSE(second.move);
    EXPECT_EQ(first.score, board_size - 2);
    EXPECT_EQ(second.score, 2 - board_size);
}

} // namespace
} // namespace pretahovana
