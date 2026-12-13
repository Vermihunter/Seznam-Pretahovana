#include <players/classical/random_player.hpp>

#include <gtest/gtest.h>

namespace pretahovana {
namespace {

TEST(RandomPlayerTest, SameSeedReplaysALegalGameThroughTheLastMove) {
    Board<> board;
    RandomPlayer<> player(113), replay(113);
    Side side = Side::first;
    while (!board.is_terminal()) {
        const auto result = player.choose_move(board, side, {});
        ASSERT_TRUE(result.move);
        ASSERT_EQ(result.move, replay.choose_move(board, side, {}).move);
        const auto next = board.play(side, *result.move);
        ASSERT_TRUE(next);
        side = *next;
    }
    EXPECT_FALSE(player.choose_move(board, side, {}).move);
}

TEST(RandomPlayerTest, SamplesEachOfThreeScatteredVacancies) {
    using Geometry = HexGeometry<4>;
    constexpr Bitboard vacancies = 1 | (Bitboard{1} << 29) | (Bitboard{1} << 60);
    const auto board =
        Board<Geometry>::from_stones(Geometry::valid_cell_mask ^ vacancies, 0).value();
    RandomPlayer<Geometry> player(17);
    Bitboard seen = 0;
    for (int i = 0; i < 128; ++i) {
        const auto result = player.choose_move(board, Side::second, {});
        ASSERT_TRUE(result.move);
        ASSERT_LT(result.move->hole, Geometry::board_size);
        seen |= Bitboard{1} << result.move->hole;
    }
    EXPECT_EQ(seen, vacancies);
}

} // namespace
} // namespace pretahovana
