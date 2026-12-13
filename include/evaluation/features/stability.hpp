#pragma once

#include <core/board/board.hpp>

#include <bit>

namespace pretahovana {

// Stones with no empty neighbour keep their colour for the rest of the game.
// Other stones may also be safe, depending on which captures are possible.
template<class Geometry>
constexpr Bitboard permanent_stones(const Board<Geometry>& board, Side side) {
    Bitboard stones = side == Side::first ? board.first_stones() : board.second_stones();
    for (Bitboard empty = board.legal_moves(); empty && stones; empty &= empty - 1) {
        stones &= ~Geometry::neighbour_masks[std::countr_zero(empty)];
    }
    return stones;
}

} // namespace pretahovana
