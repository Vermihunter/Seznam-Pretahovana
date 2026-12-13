#pragma once

#include <core/board/board.hpp>

#include <bit>
#include <limits>
#include <optional>

namespace pretahovana {

struct NegamaxResult {
    int score;                // Stone margin for the side to move, estimated if search stops early.
    std::optional<Move> move; // Empty when no move was searched.
};

// Examine every continuation to the end. Intended for small endgames.
// Equally good moves are resolved in favor of the lowest hole index.
template <class Geometry>
NegamaxResult exhaustive_negamax(const Board<Geometry>& board, Side side) {
    Bitboard remaining = board.legal_moves();
    if (remaining == 0)
        return {board.score(side), std::nullopt};

    NegamaxResult best{std::numeric_limits<int>::lowest(), std::nullopt};
    while (remaining != 0) {
        const Move move{static_cast<std::uint8_t>(std::countr_zero(remaining))};
        remaining &= remaining - 1;

        auto child = board;
        const Side opponent = child.play_unchecked(side, move);
        const int score = -exhaustive_negamax(child, opponent).score;
        if (score > best.score)
            best = {score, move};
    }
    return best;
}

} // namespace pretahovana
