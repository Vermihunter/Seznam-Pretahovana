#pragma once

#include <core/coordinates.hpp>

#include <array>

namespace pretahovana {

// Bit n of neighbour_masks[h] is set exactly when hole n touches hole h.
inline constexpr auto neighbour_masks = [] {
    constexpr std::array<Axial, 6> directions{{
        {1, 0}, {0, 1}, {-1, 1}, {-1, 0}, {0, -1}, {1, -1}
    }};
    std::array<Bitboard, board_size> masks{};
    for (int hole = 0; hole < board_size; ++hole) {
        const Axial cell = *to_axial(hole);
        for (const Axial step : directions) {
            if (const auto other = to_hole({cell.q + step.q, cell.r + step.r})) {
                masks[hole] |= Bitboard{1} << *other;
            }
        }
    }
    return masks;
}();

} // namespace pretahovana
