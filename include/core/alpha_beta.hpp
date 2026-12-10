#pragma once

#include <core/evaluator.hpp>
#include <core/negamax.hpp>

#include <algorithm>
#include <cstdint>
#include <stdexcept>

namespace pretahovana {

enum class ScoreBound { exact, lower, upper };

struct AlphaBetaResult {
    int score;
    std::optional<Move> move; // Guaranteed optimal for an exact result.
    ScoreBound bound;
    std::uint64_t nodes_visited; // Includes the root and leaves.
};

namespace detail {

template<class Geometry>
NegamaxResult alpha_beta_search(const Board<Geometry>& board, Side side, int depth,
                                const IEvaluator<Geometry>& evaluator, std::int64_t alpha,
                                std::int64_t beta, std::uint64_t& nodes) {
    ++nodes;
    Bitboard remaining = board.legal_moves();
    if (remaining == 0) return {board.score(side), std::nullopt};
    if (depth == 0) return {evaluator.evaluate(board, side), std::nullopt};

    NegamaxResult best{std::numeric_limits<int>::lowest(), std::nullopt};
    while (remaining != 0) {
        const Move move{static_cast<std::uint8_t>(std::countr_zero(remaining))};
        remaining &= remaining - 1;

        auto child = board;
        const Side opponent = child.play_unchecked(side, move);
        const int score = -alpha_beta_search(child, opponent, depth - 1, evaluator, -beta, -alpha, nodes).score;
        if (score > best.score) best = {score, move};
        if (best.score >= beta) break;
        alpha = std::max<std::int64_t>(alpha, best.score);
    }
    return best;
}

} // namespace detail

// The default window covers all legal scores. A fail-low score is an upper
// bound on the true value; a fail-high score is a lower bound.
template<class Geometry>
AlphaBetaResult alpha_beta_negamax(const Board<Geometry>& board, Side side, int depth,
                                   const IEvaluator<Geometry>& evaluator,
                                   int alpha = -Geometry::board_size - 1, int beta = Geometry::board_size + 1) {
    if (depth < 0) throw std::invalid_argument("Search depth must be nonnegative");
    if (alpha >= beta) throw std::invalid_argument("Alpha must be less than beta");

    std::uint64_t nodes = 0;
    const auto best = detail::alpha_beta_search(board, side, depth, evaluator, alpha, beta, nodes);
    auto bound = ScoreBound::exact;
    if (best.score <= alpha) bound = ScoreBound::upper;
    if (best.score >= beta) bound = ScoreBound::lower;
    return {best.score, best.move, bound, nodes};
}

} // namespace pretahovana
