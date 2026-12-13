#pragma once

#include <core/board/board.hpp>
#include <core/random_move.hpp>

namespace pretahovana {

// Prefer the largest immediate capture for the mover. Sample uniformly among tied moves.
struct CaptureGainPolicy {
    std::mt19937& rng;

    template <class Geometry, class ShouldStop>
    std::optional<Move> operator()(const Board<Geometry>& board, Side side,
                                   ShouldStop&& should_stop) const {
        if (should_stop())
            return std::nullopt;
        Bitboard candidates = board.capturing_moves(side);
        Bitboard best = board.legal_moves(); // Without a capture, all legal moves tie.
        int best_gain = 0;
        while (candidates) {
            if (should_stop())
                return std::nullopt;
            const auto hole = static_cast<std::uint8_t>(std::countr_zero(candidates));
            candidates &= candidates - 1;
            const int gain = std::popcount(board.captures(side, Move{hole}));
            if (gain > best_gain) {
                best_gain = gain;
                best = 0;
            }
            if (gain == best_gain)
                best |= Bitboard{1} << hole;
        }
        if (should_stop())
            return std::nullopt;
        return random_move(best, rng);
    }
};

} // namespace pretahovana
