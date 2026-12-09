#pragma once

#include <core/geometry.hpp>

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

private:
    constexpr Board(Bitboard first, Bitboard second) : first_(first), second_(second) {}

    Bitboard first_{};
    Bitboard second_{};
};

} // namespace pretahovana
