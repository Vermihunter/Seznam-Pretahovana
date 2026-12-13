#include <evaluation/features/connectivity.hpp>

#include <gtest/gtest.h>

namespace pretahovana {
namespace {

template <class Geometry>
class ConnectivityTest : public testing::Test {
public:
    static constexpr Bitboard stone(int q, int r) {
        return Bitboard{1} << Geometry::to_hole({q, r}).value();
    }
};

using Geometries =
    testing::Types<HexGeometry<1>, HexGeometry<2>, CompetitionGeometry, HexGeometry<4>>;
TYPED_TEST_SUITE(ConnectivityTest, Geometries);

TYPED_TEST(ConnectivityTest, IsolatedStonesGiveNoAdvantage) {
    const auto stone = TestFixture::stone;
    const auto board =
        Board<TypeParam>::from_stones(stone(-1, 0) | stone(1, 0), stone(0, 0)).value();
    EXPECT_EQ(connectivity_advantage(board, Side::first), 0);
    EXPECT_EQ(connectivity_advantage(board, Side::second), 0);
}

TYPED_TEST(ConnectivityTest, TriangleAgainstAPairGivesTwoExtraConnections) {
    const auto stone = TestFixture::stone;
    const auto triangle = stone(0, 0) | stone(1, 0) | stone(0, 1);
    const auto pair = stone(-1, 0) | stone(0, -1);
    const auto board = Board<TypeParam>::from_stones(triangle, pair).value();
    EXPECT_EQ(connectivity_advantage(board, Side::first), 2);
    EXPECT_EQ(connectivity_advantage(board, Side::second), -2);

    const auto swapped = Board<TypeParam>::from_stones(pair, triangle).value();
    EXPECT_EQ(connectivity_advantage(swapped, Side::first), -2);
}

} // namespace
} // namespace pretahovana
