#include <core/geometry/geometry.hpp>

#include <gtest/gtest.h>

#include <cmath>

namespace pretahovana {
namespace {

template <int Radius>
void check_geometry(int expected_size) {
    using Board = HexGeometry<Radius>;
    EXPECT_EQ(Board::board_size, expected_size);
    EXPECT_EQ(Board::valid_cell_mask, (Bitboard{1} << expected_size) - 1);
    int index = 0;
    for (int r = -Radius - 1; r <= Radius + 1; ++r) {
        for (int q = -Radius - 1; q <= Radius + 1; ++q) {
            const Axial cell{q, r};
            const int distance = std::max({std::abs(q), std::abs(r), std::abs(q + r)});
            if (distance > Radius) {
                EXPECT_FALSE(Board::to_hole(cell));
                continue;
            }
            ASSERT_EQ(Board::to_hole(cell), index);
            ASSERT_EQ(Board::to_axial(index), cell);
            Bitboard expected = 0;
            for (int other = 0; other < expected_size; ++other) {
                const auto neighbour = Board::to_axial(other).value();
                const int dq = neighbour.q - q;
                const int dr = neighbour.r - r;
                if (std::max({std::abs(dq), std::abs(dr), std::abs(dq + dr)}) == 1) {
                    expected |= Bitboard{1} << other;
                }
            }
            EXPECT_EQ(Board::neighbour_masks[index], expected);
            ++index;
        }
    }
    EXPECT_EQ(index, expected_size);
    EXPECT_FALSE(Board::to_axial(-1));
    EXPECT_FALSE(Board::to_axial(expected_size));
}

TEST(HexGeometryTest, MatchesHexDistanceForEverySupportedRadius) {
    check_geometry<1>(7);
    check_geometry<2>(19);
    check_geometry<3>(37);
    check_geometry<4>(61);
}

} // namespace
} // namespace pretahovana
