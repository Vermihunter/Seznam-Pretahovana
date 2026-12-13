#pragma once

#include <core/types.hpp>

#include <bit>
#include <optional>
#include <random>

namespace pretahovana {

// Sample a set bit uniformly. An empty mask has no move and consumes no randomness.
inline std::optional<Move> random_move(Bitboard candidates, std::mt19937& rng) {
    if (candidates == 0)
        return std::nullopt;
    std::uniform_int_distribution<int> rank(0, std::popcount(candidates) - 1);
    for (int skip = rank(rng); skip > 0; --skip) {
        candidates &= candidates - 1;
    }
    return Move{static_cast<std::uint8_t>(std::countr_zero(candidates))};
}

} // namespace pretahovana
