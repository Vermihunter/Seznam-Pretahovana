#pragma once

#include <core/board/board.hpp>

#include <array>
#include <cmath>
#include <concepts>
#include <stdexcept>

namespace pretahovana {

// Legal holes share unit mass on a playable board. A full board has zero mass.
template <class Geometry, std::floating_point Scalar>
void validate_move_probabilities(const Board<Geometry>& board,
                                 const std::array<Scalar, Geometry::board_size>& probabilities) {
    const auto legal = board.legal_moves();
    double total = 0;
    for (std::size_t hole = 0; hole < probabilities.size(); ++hole) {
        const double probability = probabilities[hole];
        if (!std::isfinite(probability) || probability < 0 || probability > 1) {
            throw std::invalid_argument("Move probability must be finite and in [0, 1]");
        }
        if (!(legal & (Bitboard{1} << hole)) && probability != 0) {
            throw std::invalid_argument("Occupied holes must have zero probability");
        }
        total += probability;
    }
    if (std::abs(total - (legal ? 1.0 : 0.0)) > 1e-6) {
        throw std::invalid_argument("Invalid total move probability");
    }
}

} // namespace pretahovana
