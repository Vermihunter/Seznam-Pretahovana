#pragma once

#include <core/board/board.hpp>

#include <bit>

namespace pretahovana {

// Remove candidates adjacent to an empty hole; only those stones could change color.
template <class Geometry>
constexpr Bitboard permanent_stones_in(const Board<Geometry>& board, Bitboard candidates) {
    for (Bitboard empty = board.legal_moves(); empty && candidates; empty &= empty - 1) {
        candidates &= ~Geometry::neighbour_masks[std::countr_zero(empty)];
    }

    return candidates;
}

// Stones with no empty neighbour keep their colour for the rest of the game.
template <class Geometry>
constexpr Bitboard permanent_stones(const Board<Geometry>& board, Side side) {
    const auto stones = side == Side::first ? board.first_stones() : board.second_stones();
    return permanent_stones_in(board, stones);
}

} // namespace pretahovana
