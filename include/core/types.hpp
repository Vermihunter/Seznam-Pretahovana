#pragma once

#include <cstdint>

namespace pretahovana {

struct Move {
    std::uint8_t hole; // Zero-based hole index in row order.
    bool operator==(const Move&) const = default;
};

using Bitboard = std::uint64_t;

inline constexpr int board_size = 37;
inline constexpr Bitboard valid_cell_mask = (Bitboard{1} << board_size) - 1;

} // namespace pretahovana
