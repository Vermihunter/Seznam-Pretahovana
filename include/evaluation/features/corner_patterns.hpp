#pragma once

#include <core/geometry/padded_hex.hpp>
#include <evaluation/features/corner_weights.hpp>

#include <array>
#include <bit>
#include <utility>

namespace pretahovana::corner_patterns {

// Six cells around a corner, in the same ternary digit order used in fitting.
inline constexpr std::array<Axial, 6> corner{{{3, 0}, {3, -1}, {2, 1}, {2, 0}, {3, -2}, {1, 2}}};

struct Pattern {
    Bitboard mask{};
    std::array<int, 6> holes{};
    std::array<unsigned short, 64> ternary{};

    constexpr explicit Pattern(int rotation) {
        for (std::size_t i = 0; i < corner.size(); ++i) {
            auto cell = corner[i];
            for (int step = 0; step < rotation; ++step)
                cell = {-cell.r, cell.q + cell.r};
            holes[i] = CompetitionGeometry::to_hole(cell).value();
            mask |= Bitboard{1} << holes[i];
        }
        // PEXT orders the bits by board index. Convert to base three in corner order.
        for (int occupancy = 0; occupancy < 64; ++occupancy) {
            int power = 1;
            for (int hole : holes) {
                const int index = std::popcount(mask & ((Bitboard{1} << hole) - 1));
                if (occupancy & (1 << index))
                    ternary[occupancy] += power;
                power *= 3;
            }
        }
    }

    int digits(Bitboard stones) const {
#if defined(__BMI2__) && defined(__x86_64__)
        return ternary[_pext_u64(stones, mask)];
#else
        int result = 0;
        for (auto hole = holes.rbegin(); hole != holes.rend(); ++hole)
            result = 3 * result + ((stones >> *hole) & 1);
        return result;
#endif
    }
};

template <std::size_t Rotation>
inline constexpr Pattern pattern{Rotation};

template <std::size_t... Rotations>
inline int evaluate(Bitboard own, Bitboard enemy, int phase, std::index_sequence<Rotations...>) {
    const auto& row = corner_weights[phase];
    return (row[pattern<Rotations>.digits(own) + 2 * pattern<Rotations>.digits(enemy)] + ...);
}

inline int evaluate(Bitboard own, Bitboard enemy, int phase) {
    return evaluate(own, enemy, phase, std::make_index_sequence<6>{});
}

} // namespace pretahovana::corner_patterns
