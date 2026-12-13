#include <players/classical/greedy_player.hpp>

#include <gtest/gtest.h>

namespace pretahovana {
namespace {

TEST(GreedyPlayerTest, PrefersTheCapturingMoveFromEitherPerspective) {
    // Hole 5 is the only move that completes a surround of the enemy corner at 0.
    constexpr Bitboard attackers = (Bitboard{1} << 1) | (Bitboard{1} << 4);
    GreedyPlayer<> player;
    for (Side side : {Side::first, Side::second}) {
        const auto board = side == Side::first ? Board<>::from_stones(attackers, 1).value()
                                               : Board<>::from_stones(1, attackers).value();
        const auto result = player.choose_move(board, side, {});
        EXPECT_EQ(result.move, Move{5});
        EXPECT_EQ(result.nodes_visited, board_size - 3);
    }
}

TEST(GreedyPlayerTest, BreaksTiesAtTheLowestLegalHole) {
    const auto board = Board<HexGeometry<1>>::from_stones(1, 0).value();
    GreedyPlayer<HexGeometry<1>> player;
    EXPECT_EQ(player.choose_move(board, Side::second, {}).move, Move{1});
}

TEST(GreedyPlayerTest, ExpiredDeadlineReturnsALegalFallbackWithoutSearching) {
    const auto board = Board<>::from_stones(1, 2).value();
    const auto result = GreedyPlayer<>{}.choose_move(
        board, Side::first, {std::chrono::steady_clock::time_point::min()});
    EXPECT_EQ(result.move, Move{2});
    EXPECT_EQ(result.nodes_visited, 0u);
}

TEST(GreedyPlayerTest, ReturnsNoMoveOnFullBoard) {
    const auto board = Board<>::from_stones(valid_cell_mask, 0).value();
    const auto result = GreedyPlayer<>{}.choose_move(board, Side::first, {});
    EXPECT_FALSE(result.move);
    EXPECT_EQ(result.nodes_visited, 0u);
}

} // namespace
} // namespace pretahovana
