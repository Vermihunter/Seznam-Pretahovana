#pragma once

#include <evaluation/evaluator.hpp>
#include <players/player.hpp>
#include <search/alphabeta/alpha_beta_result.hpp>
#include <search/alphabeta/cached_search.hpp>
#include <search/alphabeta/classical_move_order.hpp>
#include <search/alphabeta/negamax.hpp>
#include <search/alphabeta/policy_move_order.hpp>
#include <search/alphabeta/search_context.hpp>
#include <search/alphabeta/search_ply.hpp>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <variant>
#include <vector>

namespace pretahovana {

namespace detail {

// Pass the rest of the hinted line to the child only when its first move matches.
inline std::span<const Move> continuation_hint(std::span<const Move> hint, Move move) {
    if (hint.empty() || hint.front() != move) {
        return {};
    }
    return hint.subspan(1);
}

// Count a cutoff and reward a quiet move in both the ply and search history.
template <class Table>
void record_cutoff(SearchContextFor<Table>& context, SearchPly& ply, Side side, Move move,
                   Bitboard quiet_moves) {
    ++context.cutoffs;
    const Bitboard bit = Bitboard{1} << move.hole;
    if (quiet_moves & bit) {
        ply.remember_cutoff(bit);
        context.history.record(side, bit);
    }
}

// Tells the move loop whether to try another move, stop at a cutoff, or propagate an interruption.
enum class CandidateOutcome { keep_searching, cutoff, interrupted };

// Searches one position within its score window using the budget shared by the search tree.
template <class Geometry, class Table>
struct AlphaBetaNode {
    const Board<Geometry>& board;
    Side side;
    int depth;

    // The evaluator, table and budget are shared by all descendants.
    const ILeafEvaluator<Geometry>& evaluator;
    std::int64_t alpha;
    std::int64_t beta;
    SearchContextFor<Table>& context;

    // Each child gets the matching hint suffix and its own ply storage.
    std::span<const Move> hint;
    std::span<SearchPly> plies;
    const PolicyValuePredictor<Geometry>* policy;

    // Search this position within its window, returning an empty result if interrupted.
    std::optional<NegamaxResult> search() {
        // Leave this node unvisited once the shared search budget is spent.
        if (context.budget_exhausted()) {
            return std::nullopt;
        }

        // Count terminal positions and evaluated leaves as visited nodes.
        const bool at_root = context.nodes == 0;
        ++context.nodes;
        auto& line = plies.front().line;
        line.clear();

        const Bitboard legal = board.legal_moves();
        // A full board gives the final score even at the depth limit.
        if (legal == 0) {
            return NegamaxResult{board.score(side), std::nullopt};
        }

        // At the search horizon, estimate the position before expanding another move.
        if (depth == 0) {
            return evaluate_leaf();
        }

        // A cache miss can still supply the first move to try.
        const auto key = PositionKey::from(board, side);
        Bitboard table_move = 0;
        if (auto hit = probe_cache(context.table, key, board, side, depth, legal, alpha, beta,
                                   table_move, line)) {
            return hit;
        }

        // Classify the result against the window before any child raised alpha.
        const auto original_alpha = alpha;
        auto best = search_moves(legal, table_move, at_root);
        if (best && context.table && !context.node_deadline_reached(at_root)) {
            const auto bound = classify_score(best->score, original_alpha, beta);
            context.table->store({key, depth, bound, best->score, best->move});
        }

        return best;
    }

private:
    // Ask the evaluator for a horizon score within the remaining time.
    std::optional<NegamaxResult> evaluate_leaf() const {
        const auto score = evaluator.evaluate_leaf(board, side, context.limits.deadline);
        // A missing leaf estimate makes this iteration incomplete.
        if (!score) {
            return std::nullopt;
        }

        return NegamaxResult{*score, std::nullopt};
    }

    // Rank the remaining moves with the policy, returning an empty span for classical fallback.
    std::span<const Bitboard> rank_by_policy(Bitboard remaining) {
        auto& groups = plies.front().policy_groups;
        // Let policy inference check the deadline while it runs.
        const auto expired = [&] { return context.deadline_reached(); };

        if (policy_move_groups(board, side, *policy, expired, remaining, groups)) {
            return groups;
        }

        return {};
    }

    // Search legal moves in priority order until the node finishes, cuts off, or is interrupted.
    std::optional<NegamaxResult> search_moves(Bitboard legal, Bitboard table_move, bool at_root) {
        // At a full-window root, equal scores must favor the lowest hole.
        const bool full_window_root =
            at_root && alpha < -Geometry::board_size && beta > Geometry::board_size;
        const auto& ply = plies.front();
        const auto killers = ply.latest_killer | ply.previous_killer;
        const auto groups =
            classical_move_groups(board, side, legal, full_window_root,
                                  context.history.levels(side), killers, hint, table_move);

        OrderedMoves moves(groups, legal, policy != nullptr);
        // Defer policy inference until the move iterator has tried both hints.
        auto rank_remaining = [&](Bitboard remaining) { return rank_by_policy(remaining); };
        NegamaxResult best{std::numeric_limits<int>::lowest(), std::nullopt};

        while (const auto move = moves.next(rank_remaining)) {
            // Check the clock before starting each root move, even with periodic checks below it.
            if (at_root && context.deadline_reached()) {
                return std::nullopt;
            }

            const auto outcome = search_candidate(*move, full_window_root, best);
            // Propagate the interruption so iterative deepening keeps the last completed depth.
            if (outcome == CandidateOutcome::interrupted) {
                return std::nullopt;
            }

            if (outcome == CandidateOutcome::cutoff) {
                // Count a cutoff only when it actually skips a legal move.
                if (moves.remaining()) {
                    record_cutoff(context, plies.front(), side, *move, groups[0]);
                }
                break;
            }
        }

        return best;
    }

    // Score one move, update the best reply, and tell the caller whether to search another.
    CandidateOutcome search_candidate(Move move, bool full_window_root, NegamaxResult& best) {
        // Widen the child window by one when this move could win an exact root tie.
        const bool prefer_tie = full_window_root && best.move && move.hole < best.move->hole;
        const auto reply = search_child(move, prefer_tie ? 1 - alpha : -alpha);
        if (!reply) {
            return CandidateOutcome::interrupted;
        }

        // The child's score is from the opponent's perspective.
        const int score = -reply->score;
        // Keep the current best line when this move loses the comparison.
        if (score < best.score || (score == best.score && !prefer_tie)) {
            return CandidateOutcome::keep_searching;
        }

        best = {score, move};
        // This move proves the lower bound needed to stop searching siblings.
        if (score >= beta) {
            return CandidateOutcome::cutoff;
        }

        // Save the continuation for a better score or the preferred equal move.
        if (score > alpha || prefer_tie) {
            plies.front().set_line(move, plies[1].line);
        }

        alpha = std::max<std::int64_t>(alpha, score);
        return CandidateOutcome::keep_searching;
    }

    // Apply the move to a board copy and search one ply deeper from the opponent's perspective.
    std::optional<NegamaxResult> search_child(Move move, std::int64_t child_beta) {
        auto child_board = board;
        const Side opponent = child_board.play_unchecked(side, move);

        AlphaBetaNode child{child_board,
                            opponent,
                            depth - 1,
                            evaluator,
                            -beta,
                            child_beta,
                            context,
                            continuation_hint(hint, move),
                            plies.subspan(1),
                            policy};
        return child.search();
    }
};

// Start the recursive search with the caller's window, budget, and per-ply storage.
template <class Geometry, class Table>
std::optional<NegamaxResult>
alpha_beta_search(const Board<Geometry>& board, Side side, int depth,
                  const ILeafEvaluator<Geometry>& evaluator, std::int64_t alpha, std::int64_t beta,
                  SearchContextFor<Table>& context, std::span<const Move> hint,
                  std::span<SearchPly> plies,
                  const PolicyValuePredictor<Geometry>* policy = nullptr) {
    AlphaBetaNode<Geometry, Table> root{board, side,    depth, evaluator, alpha,
                                        beta,  context, hint,  plies,     policy};
    return root.search();
}

// Run one fixed-depth iteration and report its result or the work completed before interruption.
// Keep the raw table as the default even when the caller passes a literal nullptr.
template <class Geometry, class Table = TranspositionTable>
std::variant<AlphaBetaResult, AbortedSearch>
alpha_beta_iteration(const Board<Geometry>& board, Side side, int depth,
                     const ILeafEvaluator<Geometry>& evaluator, SearchLimits limits, int alpha,
                     int beta, std::span<const Move> hint, std::type_identity_t<Table>* table,
                     const PolicyValuePredictor<Geometry>* policy = nullptr) {
    if (depth < 0) {
        throw std::invalid_argument("Search depth must be nonnegative");
    }

    if (alpha >= beta) {
        throw std::invalid_argument("Alpha must be less than beta");
    }

    using Clock = std::chrono::steady_clock;
    const auto start = Clock::now();
    SearchContextFor<Table> context{
        limits, table, policy == nullptr && evaluator.supports_periodic_deadline_checks()};

    // Reserve one ply for each placement, plus the leaf.
    const int horizon = std::min(depth, std::popcount(board.legal_moves()));
    std::vector<SearchPly> plies(horizon + 1);

    const auto best = alpha_beta_search(board, side, horizon, evaluator, alpha, beta, context, hint,
                                        plies, policy);
    const auto finish = Clock::now();
    const auto elapsed = finish - start;

    // The final evaluation itself may have crossed the deadline.
    if (!best || finish >= limits.deadline) {
        return AbortedSearch{context.nodes, context.cutoffs, elapsed};
    }

    const auto bound = classify_score(best->score, alpha, beta);
    AlphaBetaResult result{best->score,     best->move, bound,   context.nodes,
                           context.cutoffs, horizon,    elapsed, {}};
    if (bound == ScoreBound::exact) {
        result.principal_variation = std::move(plies.front().line);
    }

    return result;
}

} // namespace detail

// Standalone fixed-depth search. Only the legal prefix of the hint affects move ordering.
template <class Geometry>
std::variant<AlphaBetaResult, AbortedSearch> alpha_beta_negamax(
    const Board<Geometry>& board, Side side, int depth, const ILeafEvaluator<Geometry>& evaluator,
    SearchLimits limits, int alpha = -Geometry::board_size - 1, int beta = Geometry::board_size + 1,
    std::span<const Move> hint = {}, const PolicyValuePredictor<Geometry>* policy = nullptr) {
    return detail::alpha_beta_iteration(board, side, depth, evaluator, limits, alpha, beta, hint,
                                        nullptr, policy);
}

// Without a search budget, an unavailable leaf estimate is an evaluation error.
template <class Geometry>
AlphaBetaResult alpha_beta_negamax(const Board<Geometry>& board, Side side, int depth,
                                   const ILeafEvaluator<Geometry>& evaluator,
                                   int alpha = -Geometry::board_size - 1,
                                   int beta = Geometry::board_size + 1) {

    auto result = alpha_beta_negamax(board, side, depth, evaluator, SearchLimits{}, alpha, beta);
    if (auto* completed = std::get_if<AlphaBetaResult>(&result)) {
        return std::move(*completed);
    }
    throw std::runtime_error("Alpha-beta could not evaluate a leaf");
}

} // namespace pretahovana
