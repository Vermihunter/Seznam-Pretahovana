#pragma once

#include <evaluation/evaluator.hpp>
#include <search/alphabeta/negamax.hpp>

#include <stdexcept>

namespace pretahovana {

// Depth counts individual moves by either side. At zero, return a score without choosing a move.
// As in exhaustive search, ties favor the lowest legal hole index.
template <class Geometry>
NegamaxResult depth_limited_negamax(const Board<Geometry>& board, Side side, int depth,
                                    const IEvaluator<Geometry>& evaluator) {
    if (depth < 0)
        throw std::invalid_argument("Search depth must be nonnegative");

    Bitboard remaining = board.legal_moves();
    if (remaining == 0)
        return {board.score(side), std::nullopt};
    if (depth == 0)
        return {evaluator.evaluate(board, side), std::nullopt};

    NegamaxResult best{std::numeric_limits<int>::lowest(), std::nullopt};
    while (remaining != 0) {
        const Move move{static_cast<std::uint8_t>(std::countr_zero(remaining))};
        remaining &= remaining - 1;

        auto child = board;
        const Side opponent = child.play_unchecked(side, move);
        const int score = -depth_limited_negamax(child, opponent, depth - 1, evaluator).score;
        if (score > best.score)
            best = {score, move};
    }
    return best;
}

} // namespace pretahovana
