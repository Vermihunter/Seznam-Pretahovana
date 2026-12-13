#include <core/types.hpp>

#include <gtest/gtest.h>

#include <limits>

namespace pretahovana {

TEST(GameTypesTest, ValidCellMaskMatchesThePlayableHoles) {
    EXPECT_EQ(board_size, 37);
    for (int bit = 0; bit < std::numeric_limits<Bitboard>::digits; ++bit) {
        const bool mask_includes_bit = (valid_cell_mask & (Bitboard{1} << bit)) != 0;
        EXPECT_EQ(mask_includes_bit, bit <= 36) << "bit " << bit;
    }
}

} // namespace pretahovana
