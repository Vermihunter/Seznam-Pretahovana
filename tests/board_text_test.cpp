#include <core/board/board_text.hpp>

#include <gtest/gtest.h>

namespace pretahovana {
namespace {

template <class Geometry>
class BoardTextTest : public testing::Test {};
using Geometries =
    testing::Types<HexGeometry<1>, HexGeometry<2>, CompetitionGeometry, HexGeometry<4>>;
TYPED_TEST_SUITE(BoardTextTest, Geometries);

TYPED_TEST(BoardTextTest, RoundTripsOwnershipInBothPerspectives) {
    const Bitboard last = Bitboard{1} << (TypeParam::board_size - 1);
    const auto board = Board<TypeParam>::from_stones(1, last).value();
    for (Side side : {Side::first, Side::second}) {
        std::string expected(TypeParam::board_size, '.');
        expected.front() = side == Side::first ? 'x' : 'o';
        expected.back() = side == Side::second ? 'x' : 'o';
        EXPECT_EQ(encode_board(board, side), expected);
        const auto decoded = decode_board<TypeParam>(expected, side);
        ASSERT_TRUE(decoded);
        EXPECT_EQ(decoded->first_stones(), 1u);
        EXPECT_EQ(decoded->second_stones(), last);
    }
}

TEST(BoardText, RoundTripsEmptyFullAndOfficialCompetitionPositions) {
    for (const auto& text : {std::string(37, '.'), std::string(37, 'x'),
                             std::string("x....x.....oo....oo...........x...o..")}) {
        for (Side side : {Side::first, Side::second}) {
            const auto board = decode_board(text, side);
            ASSERT_TRUE(board);
            EXPECT_EQ(encode_board(*board, side), text);
        }
    }
}

TEST(BoardText, RejectsWrongLengthsAndUnknownCharacters) {
    EXPECT_FALSE(decode_board("", Side::first));
    EXPECT_FALSE(decode_board(std::string(36, '.'), Side::first));
    EXPECT_FALSE(decode_board(std::string(38, '.'), Side::second));
    for (char invalid : {'X', ' ', '\n', '\0'}) {
        std::string text(37, '.');
        text.back() = invalid;
        EXPECT_FALSE(decode_board(text, Side::second));
    }
}

} // namespace
} // namespace pretahovana
