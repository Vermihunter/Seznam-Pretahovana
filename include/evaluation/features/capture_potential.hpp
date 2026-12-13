#pragma once

#include <core/board/board.hpp>
#include <evaluation/features/vulnerability.hpp>

namespace pretahovana {

// Immediate captures available to one player in the current position.
struct CapturePotential {
    int total_opportunities{}; // One per legal placement and stone it would flip.
    int distinct_stones{};     // Each capturable opponent stone counted once.
};

template <class Geometry>
constexpr CapturePotential capture_potential(const Board<Geometry>& board, Side attacker) {
    const Side defender = attacker == Side::first ? Side::second : Side::first;
    Bitboard targets = vulnerable_stones(board, defender);
    const Bitboard empty = board.legal_moves();
    CapturePotential result{.distinct_stones = std::popcount(targets)};
    // Every empty neighbour of a vulnerable stone is a placement that flips it.
    for (; targets; targets &= targets - 1) {
        const auto neighbours = Geometry::neighbour_masks[std::countr_zero(targets)];
        result.total_opportunities += std::popcount(neighbours & empty);
    }
    return result;
}

} // namespace pretahovana
