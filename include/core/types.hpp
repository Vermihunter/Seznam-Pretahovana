#pragma once

#include <core/geometry/geometry.hpp>

#include <cstdint>

namespace pretahovana {

enum class Side { first, second };

struct Move {
    std::uint8_t hole; // Zero-based hole index in row order.
    bool operator==(const Move&) const = default;
};

inline constexpr int board_size = CompetitionGeometry::board_size;
inline constexpr Bitboard valid_cell_mask = CompetitionGeometry::valid_cell_mask;

} // namespace pretahovana
