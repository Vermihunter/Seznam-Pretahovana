#pragma once

#include <bit>
#include <cstdint>

namespace pretahovana {

using Bitboard = std::uint64_t;

namespace detail {

// Remove the lowest set bit from a nonempty mask and return its hole index.
constexpr int pop_lowest_hole(Bitboard& mask) {
    const int hole = std::countr_zero(mask);
    mask &= mask - 1;
    return hole;
}

} // namespace detail
} // namespace pretahovana
