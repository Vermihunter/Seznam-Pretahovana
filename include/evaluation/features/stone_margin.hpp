#pragma once

#include <core/board/board.hpp>
#include <core/geometry/padded_hex.hpp>
#include <evaluation/features/corner_patterns.hpp>

#include <algorithm>
#include <array>
#include <numeric>

namespace pretahovana {

namespace stone_margin {
using Features = std::array<int, 31>;

inline constexpr auto boundary = [] {
    Bitboard mask = 0;
    for (int h = 0; h < CompetitionGeometry::board_size; ++h) {
        if (std::popcount(CompetitionGeometry::neighbour_masks[h]) < 6)
            mask |= Bitboard{1} << padded_hex::cell_index(h);
    }
    return mask;
}();

inline constexpr auto corners = [] {
    Bitboard mask = 0;
    for (int h = 0; h < CompetitionGeometry::board_size; ++h) {
        if (std::popcount(CompetitionGeometry::neighbour_masks[h]) == 3)
            mask |= Bitboard{1} << padded_hex::cell_index(h);
    }
    return mask;
}();

inline int difference(Bitboard own, Bitboard enemy) {
    return std::popcount(own) - std::popcount(enemy);
}

// All masks use padded geometry. Capture targets can flip on at least one legal
// placement.
inline Features features(Bitboard own, Bitboard enemy) {
    using namespace padded_hex;
    const auto empty = board_mask ^ (own | enemy);
    const auto open = adjacent(empty);
    const auto last_neighbor = open & ~supported_twice(empty);
    const auto own_neighbors = adjacent(own), enemy_neighbors = adjacent(enemy);
    const auto own_support = supported_twice(own), enemy_support = supported_twice(enemy);
    const auto targets = open & enemy & own_support;
    const auto exposed = open & own & enemy_support;
    // Each group of three directions is added as a two-bit neighbor count.
    // The total reaches three if both high bits are set, or one high bit
    // and at least one of the low bits are set.
    const auto supported_three_times = [](Bitboard stones) {
        const auto up = stones << 8, down = stones >> 8, diagonal = stones << 7;
        const auto opposite = stones >> 7, east = stones << 1, west = stones >> 1;
        const auto vertical_parity = up ^ down, other_parity = opposite ^ east;
        const auto high = (up & down) | (vertical_parity & diagonal);
        const auto other_high = (opposite & east) | (other_parity & west);
        const auto low = vertical_parity ^ diagonal, other_low = other_parity ^ west;
        return (high & other_high) | ((high | other_high) & (low | other_low));
    };
    const auto enemy3 = supported_three_times(enemy), own3 = supported_three_times(own);
    const auto empty3 = supported_three_times(empty);
    const auto prepare = open & enemy & own_neighbors & ~own_support;
    const auto reply = open & own & enemy_neighbors & ~enemy_support;
    return {
        difference(own, enemy),
        std::popcount(targets),
        std::popcount(exposed),
        targets != 0,
        (empty & supported_twice(targets)) != 0,
        difference(own & ~open, enemy & ~open),
        difference(own & last_neighbor, enemy & last_neighbor),
        difference(own & own_neighbors, enemy & enemy_neighbors),
        difference(empty & own_support, empty & enemy_support),
        difference(empty & own_neighbors & ~enemy_neighbors,
                   empty & enemy_neighbors & ~own_neighbors),
        difference(own & boundary, enemy & boundary),
        difference(own & corners, enemy & corners),
        difference(targets & last_neighbor, exposed & last_neighbor),
        difference(own & ~enemy_neighbors, enemy & ~own_neighbors),
        difference(own & own_support, enemy & enemy_support),
        difference(empty & adjacent(targets), empty & adjacent(exposed)),
        (empty & supported_twice(exposed)) != 0,
        difference(own & own3, enemy & enemy3),
        difference(own & enemy3, enemy & own3),
        difference(empty & own3, empty & enemy3),
        difference(empty & own_support & enemy_neighbors, empty & enemy_support & own_neighbors),
        difference(targets & ~enemy_support, exposed & ~own_support),
        difference(prepare, reply),
        difference(empty & supported_twice(prepare), empty & supported_twice(reply)),
        difference(own & ~empty3, enemy & ~empty3),
        difference(own & boundary & own_neighbors, enemy & boundary & enemy_neighbors),
        difference(own & boundary & own_support, enemy & boundary & enemy_support),
        difference(own & corners & enemy_neighbors, enemy & corners & own_neighbors),
        difference(own & own_support & ~enemy_neighbors, enemy & enemy_support & ~own_neighbors),
        difference(empty & ~adjacent(enemy_neighbors & board_mask),
                   empty & ~adjacent(own_neighbors & board_mask)),
        difference(empty & own_support & ~enemy_neighbors, empty & enemy_support & ~own_neighbors)};
}

inline int estimate_sixteenths(const Board<>& board, Side side) {
    const auto own = side == Side::first ? board.first_stones() : board.second_stones();
    const auto enemy = board.occupancy() ^ own;
    const int occupied = std::popcount(own | enemy);
    const int phase = (occupied >= 14) + (occupied >= 20) + (occupied >= 26);
    const auto& row = corner_patterns::linear_weights[phase];
    const auto terms = features(padded_hex::padded(own), padded_hex::padded(enemy));
    const int sum = std::inner_product(terms.begin(), terms.end(), row, 0);
    return std::clamp(sum + corner_patterns::evaluate(own, enemy, phase), -16 * board_size,
                      16 * board_size);
}

} // namespace stone_margin
} // namespace pretahovana
