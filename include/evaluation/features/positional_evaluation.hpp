#pragma once

#include <core/board/board.hpp>
#include <evaluation/score_perspective.hpp>

#include <bit>
#include <cstdint>

namespace pretahovana {

// Contribution per owned hole. Zero weights disable the positional feature.
struct PositionalWeights {
    std::int32_t corner{};
    std::int32_t edge{}; // Boundary holes between corners.
    std::int32_t interior{};
};

// Weighted value of this side's occupied holes minus its opponent's.
template <class Geometry>
constexpr std::int64_t positional_advantage(const Board<Geometry>& board, Side side,
                                            PositionalWeights weights) {
    // Classify holes once for each geometry using the number of neighbours.
    constexpr auto holes_with_degree = [](int degree) {
        Bitboard mask = 0;
        for (int hole = 0; hole < Geometry::board_size; ++hole) {
            if (std::popcount(Geometry::neighbour_masks[hole]) == degree) {
                mask |= Bitboard{1} << hole;
            }
        }
        return mask;
    };
    constexpr Bitboard corners = holes_with_degree(3);
    constexpr Bitboard edges = holes_with_degree(4);
    constexpr Bitboard interior = holes_with_degree(6);

    // Widen the margin before multiplying by a configured weight.
    const auto difference = [&](Bitboard holes) -> std::int64_t {
        return std::popcount(board.first_stones() & holes) -
               std::popcount(board.second_stones() & holes);
    };
    const auto score = weights.corner * difference(corners) + weights.edge * difference(edges) +
                       weights.interior * difference(interior);
    return score_for_side(score, side);
}

} // namespace pretahovana
