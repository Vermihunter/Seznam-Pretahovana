#pragma once

#include <core/types.hpp>

#if defined(__BMI2__) && defined(__x86_64__)
#include <immintrin.h>
#endif

#include <array>
#include <bit>
#include <type_traits>

namespace pretahovana::padded_hex {
// An 8-bit row stride lets six shifts find neighbours of every stone at once.
constexpr int cell_index(int hole) {
    const auto [q, r] = CompetitionGeometry::to_axial(hole).value();
    return 8 * (r + 3) + q + 3;
}

// The seven rows occupy consecutive bits in hole order. Insert one gap pattern per row.
constexpr Bitboard pad_rows(Bitboard compact) {
    constexpr auto row = [](Bitboard bits, int offset, int width, int target) {
        return ((bits >> offset) & ((Bitboard{1} << width) - 1)) << target;
    };
    return row(compact, 0, 4, 3) | row(compact, 4, 5, 10) | row(compact, 9, 6, 17) |
           row(compact, 15, 7, 24) | row(compact, 22, 6, 32) | row(compact, 28, 5, 40) |
           row(compact, 33, 4, 48);
}

constexpr Bitboard board_mask = pad_rows(CompetitionGeometry::valid_cell_mask);

constexpr Bitboard padded(Bitboard compact) {
#if defined(__BMI2__) && defined(__x86_64__)
    if (!std::is_constant_evaluated())
        return _pdep_u64(compact, board_mask);
#endif
    return pad_rows(compact);
}

// Verify that every compact hole maps to its designated padded bit.
constexpr bool padding_matches_geometry() {
    for (int h = 0; h < CompetitionGeometry::board_size; ++h) {
        if (padded(Bitboard{1} << h) != (Bitboard{1} << cell_index(h))) {
            return false;
        }
    }
    return true;
}
static_assert(padding_matches_geometry());

constexpr Bitboard adjacent(Bitboard stones) {
    return (stones << 8) | (stones >> 8) | (stones << 7) | (stones >> 7) | (stones << 1) |
           (stones >> 1);
}

// Expand each compact neighbour mask into its padded row.
constexpr auto make_neighbour_masks() {
    std::array<Bitboard, 64> masks{};
    for (int h = 0; h < CompetitionGeometry::board_size; ++h) {
        masks[cell_index(h)] = padded(CompetitionGeometry::neighbour_masks[h]);
    }
    return masks;
}

constexpr auto neighbours = make_neighbour_masks();

// Verify shifted neighbours against the competition geometry for every hole.
constexpr bool adjacency_matches_geometry() {
    for (int h = 0; h < CompetitionGeometry::board_size; ++h) {
        const int cell = cell_index(h);
        if ((adjacent(Bitboard{1} << cell) & board_mask) != neighbours[cell]) {
            return false;
        }
    }
    return true;
}
static_assert(adjacency_matches_geometry());

// A neighbour of the new stone can flip if two other friendly stones already touch it.
constexpr Bitboard supported_twice(Bitboard stones) {
    const auto east = stones << 1, west = stones >> 1;
    const auto north = stones << 8, south = stones >> 8;
    const auto diagonal = stones << 7, opposite = stones >> 7;
    const auto horizontal = east | west, vertical = north | south;
    return (east & west) | (north & south) | (diagonal & opposite) | (horizontal & vertical) |
           ((horizontal | vertical) & (diagonal | opposite));
}

} // namespace pretahovana::padded_hex
