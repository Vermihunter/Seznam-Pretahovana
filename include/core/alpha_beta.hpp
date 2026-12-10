#pragma once

#include <core/evaluator.hpp>
#include <core/negamax.hpp>
#include <core/player.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <variant>
#include <stdexcept>

namespace pretahovana {

enum class ScoreBound { exact, lower, upper };

struct AlphaBetaResult {
    int score;
    std::optional<Move> move; // Guaranteed optimal for an exact result.
    ScoreBound bound;
    std::uint64_t nodes_visited; // One per search call, including the root and leaves.
    std::uint64_t cutoffs; // Nodes where reaching beta skipped at least one remaining move.
    int completed_depth; // Completed search horizon in plies, capped by the number of empty holes.
    std::chrono::steady_clock::duration elapsed;
};

// An interrupted search reports work performed, but has no move, score or bound.
struct AbortedSearch {
    std::uint64_t nodes_visited;
    std::uint64_t cutoffs;
    std::chrono::steady_clock::duration elapsed;
};

namespace detail {

// A placement can flip at most its six neighbours. Each bucket keeps hole order.
using CaptureBuckets = std::array<Bitboard, 7>;

template<class Geometry>
CaptureBuckets group_by_capture_count(const Board<Geometry>& board, Side side) {
    Bitboard captures = board.capturing_moves(side);
    CaptureBuckets groups{board.legal_moves() & ~captures};
    for (; captures; captures &= captures - 1) {
        const Move move{static_cast<std::uint8_t>(std::countr_zero(captures))};
        const int count = std::popcount(board.captures(side, move));
        groups[count] |= Bitboard{1} << move.hole;
    }
    return groups;
}

struct SearchContext {
    SearchLimits limits;
    std::uint64_t nodes{};
    std::uint64_t cutoffs{};

    bool deadline_reached() const {
        using Clock = std::chrono::steady_clock;
        return limits.deadline != Clock::time_point::max() && Clock::now() >= limits.deadline;
    }
};

template<class Geometry>
std::optional<NegamaxResult> alpha_beta_search(const Board<Geometry>& board, Side side, int depth,
                                const IEvaluator<Geometry>& evaluator, std::int64_t alpha,
                                std::int64_t beta, SearchContext& context) {
    if (context.nodes >= context.limits.node_limit || context.deadline_reached()) return std::nullopt;
    ++context.nodes;
    Bitboard remaining = board.legal_moves();
    if (remaining == 0) return NegamaxResult{board.score(side), std::nullopt};
    if (depth == 0) return NegamaxResult{evaluator.evaluate(board, side), std::nullopt};

    NegamaxResult best{std::numeric_limits<int>::lowest(), std::nullopt};
    // Keep the lowest optimal hole at a full-window root, as in reference Negamax.
    const bool full_window_root = context.nodes == 1 && alpha < -Geometry::board_size && beta > Geometry::board_size;
    const auto groups = full_window_root ? CaptureBuckets{remaining} : group_by_capture_count(board, side);
    for (auto group = groups.rbegin(); group != groups.rend(); ++group) {
        for (Bitboard moves = *group; moves; moves &= moves - 1) {
            const Move move{static_cast<std::uint8_t>(std::countr_zero(moves))};
            remaining &= ~(Bitboard{1} << move.hole);
            auto child = board;
            const Side opponent = child.play_unchecked(side, move);
            const auto reply = alpha_beta_search(child, opponent, depth - 1, evaluator, -beta, -alpha, context);
            if (!reply) return std::nullopt;
            const int score = -reply->score;
            if (score > best.score) best = {score, move};
            if (best.score >= beta) {
                if (remaining) ++context.cutoffs;
                return best;
            }
            alpha = std::max<std::int64_t>(alpha, best.score);
        }
    }
    return best;
}

} // namespace detail

// The default window covers all legal scores. A fail-low score is an upper
// bound on the true value; a fail-high score is a lower bound.
template<class Geometry>
std::variant<AlphaBetaResult, AbortedSearch> alpha_beta_negamax(
    const Board<Geometry>& board, Side side, int depth, const IEvaluator<Geometry>& evaluator,
    SearchLimits limits, int alpha = -Geometry::board_size - 1, int beta = Geometry::board_size + 1) {
    if (depth < 0) throw std::invalid_argument("Search depth must be nonnegative");
    if (alpha >= beta) throw std::invalid_argument("Alpha must be less than beta");

    using Clock = std::chrono::steady_clock;
    const auto start = Clock::now();
    detail::SearchContext context{limits};
    const auto best = detail::alpha_beta_search(board, side, depth, evaluator, alpha, beta, context);
    const auto finish = Clock::now();
    const auto elapsed = finish - start;
    // The final evaluation itself may have crossed the deadline.
    if (!best || finish >= limits.deadline) {
        return AbortedSearch{context.nodes, context.cutoffs, elapsed};
    }
    auto bound = ScoreBound::exact;
    if (best->score <= alpha) bound = ScoreBound::upper;
    if (best->score >= beta) bound = ScoreBound::lower;
    return AlphaBetaResult{best->score, best->move, bound, context.nodes, context.cutoffs,
                           std::min(depth, std::popcount(board.legal_moves())), elapsed};
}

// Unlimited searches always return a completed result.
template<class Geometry>
AlphaBetaResult alpha_beta_negamax(const Board<Geometry>& board, Side side, int depth,
                                   const IEvaluator<Geometry>& evaluator,
                                   int alpha = -Geometry::board_size - 1, int beta = Geometry::board_size + 1) {
    return std::get<AlphaBetaResult>(alpha_beta_negamax(board, side, depth, evaluator, SearchLimits{}, alpha, beta));
}

} // namespace pretahovana
