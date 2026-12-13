#include <core/board/board_render.hpp>

#include <gtest/gtest.h>

namespace pretahovana {
namespace {

TEST(BoardRenderTest, RendersCompetitionRowsInHoleOrder) {
    const auto board = decode_board("x....x.....oo....oo...........x...o..", Side::first);
    ASSERT_TRUE(board);
    EXPECT_EQ(render_board(*board, Side::first), "   x . . .\n"
                                                 "  . x . . .\n"
                                                 " . . o o . .\n"
                                                 ". . o o . . .\n"
                                                 " . . . . . .\n"
                                                 "  . . x . .\n"
                                                 "   . o . .\n");
}

TEST(BoardRenderTest, RespectsRadiusAndPerspective) {
    const auto board = decode_board<HexGeometry<1>>("x.....o", Side::first);
    ASSERT_TRUE(board);
    EXPECT_EQ(render_board(*board, Side::second), " o .\n. . .\n . x\n");
}

} // namespace
} // namespace pretahovana
