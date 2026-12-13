#include <core/geometry/coordinates.hpp>

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdlib>
#include <limits>

namespace pretahovana {

TEST(CoordinatesTest, RoundTripsEveryHoleInRowMajorOrder) {
    int hole = 0;
    for (int r = -3; r <= 3; ++r) {
        for (int q = -3; q <= 3; ++q) {
            if (q + r < -3 || q + r > 3) {
                continue;
            }
            const Axial expected{q, r};
            EXPECT_EQ(to_axial(hole), expected) << "hole " << hole;
            EXPECT_EQ(to_hole(expected), hole);
            ++hole;
        }
    }
    EXPECT_EQ(hole, board_size);
}

TEST(CoordinatesTest, RejectsCellsOutsideAllSixEdges) {
    for (int r = -4; r <= 4; ++r) {
        for (int q = -4; q <= 4; ++q) {
            if (std::max({std::abs(q), std::abs(r), std::abs(q + r)}) > 3) {
                EXPECT_FALSE(to_hole({q, r})) << q << ", " << r;
            }
        }
    }
    EXPECT_FALSE(to_hole({std::numeric_limits<int>::max(), 1}));
    EXPECT_FALSE(to_hole({0, std::numeric_limits<int>::min()}));
}

TEST(CoordinatesTest, RejectsInvalidHoleIndices) {
    EXPECT_FALSE(to_axial(-1));
    EXPECT_FALSE(to_axial(board_size));
}

} // namespace pretahovana
