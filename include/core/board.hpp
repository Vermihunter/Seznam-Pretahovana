#pragma once

#include <core/types.hpp>

#include <bit>

#include <optional>

namespace pretahovana {

template<class Geometry = CompetitionGeometry>
class Board {
public:
    constexpr Board() = default;

    static constexpr std::optional<Board> from_stones(Bitboard first, Bitboard second) {
        const Bitboard occupied = first | second;
        if ((first & second) != 0 || (occupied & ~Geometry::valid_cell_mask) != 0) {
            return std::nullopt;
        }
        return Board(first, second);
    }

    constexpr Bitboard first_stones() const { return first_; }
    constexpr Bitboard second_stones() const { return second_; }
    constexpr Bitboard occupancy() const { return first_ | second_; }
    constexpr Bitboard legal_moves() const { return Geometry::valid_cell_mask & ~occupancy(); }

    // Evaluate a placement without changing ownership until every candidate is checked.
    constexpr Bitboard captures(Side side, Move move) const {
        if (move.hole >= Geometry::board_size) {
            return 0;
        }
        const Bitboard placed = Bitboard{1} << move.hole;
        if ((occupancy() & placed) != 0) {
            return 0;
        }
        const Bitboard friendly = (side == Side::first ? first_ : second_) | placed;
        const Bitboard enemy = side == Side::first ? second_ : first_;
        Bitboard candidates = Geometry::neighbour_masks[move.hole] & enemy;
        Bitboard result = 0;
        while (candidates != 0) {
            const int hole = std::countr_zero(candidates);
            if (std::popcount(Geometry::neighbour_masks[hole] & friendly) >= 3) {
                result |= Bitboard{1} << hole;
            }
            candidates &= candidates - 1;
        }
        return result;
    }

private:
    constexpr Board(Bitboard first, Bitboard second) : first_(first), second_(second) {}

    Bitboard first_{};
    Bitboard second_{};
};

} // namespace pretahovana
