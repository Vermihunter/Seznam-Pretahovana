#pragma once

#include <core/board/board.hpp>

namespace pretahovana {

// Friendly adjacent pairs minus opposing adjacent pairs, counting each shared edge once.
template<class Geometry>
constexpr int connectivity_advantage(const Board<Geometry>& board, Side side) {
    const auto count_pairs = [](Bitboard stones) {
        int pairs = 0;
        while (stones) {
            const int hole = std::countr_zero(stones);
            stones &= stones - 1;
            // Only neighbours still to be visited can start a new pair with this stone.
            pairs += std::popcount(Geometry::neighbour_masks[hole] & stones);
        }
        return pairs;
    };
    const int difference = count_pairs(board.first_stones()) - count_pairs(board.second_stones());
    return side == Side::first ? difference : -difference;
}

} // namespace pretahovana
