#pragma once

#include <search/alphabeta/cached_search.hpp>
#include <evaluation/evaluator.hpp>
#include <search/alphabeta/move_history.hpp>
#include <search/alphabeta/negamax.hpp>
#include <players/player.hpp>
#include <search/alphabeta/policy_move_order.hpp>
#include <search/alphabeta/score_bound.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <span>
#include <type_traits>
#include <vector>
#include <variant>
#include <stdexcept>

namespace pretahovana {

struct AlphaBetaResult {
    int score;
    std::optional<Move> move; // Guaranteed optimal for an exact result.
    ScoreBound bound;
    std::uint64_t nodes_visited; // One per search call, including the root and leaves.
    std::uint64_t cutoffs; // Nodes where reaching beta skipped at least one remaining move.
    int completed_depth; // Completed search horizon in plies, capped by the number of empty holes.
    std::chrono::steady_clock::duration elapsed;
    std::vector<Move> principal_variation; // Best line for an exact score.
};

// An interrupted search reports work performed, but has no move, score or bound.
struct AbortedSearch {
    std::uint64_t nodes_visited;
    std::uint64_t cutoffs;
    std::chrono::steady_clock::duration elapsed;
};

namespace detail {

// Search table and PV moves, captures, killers, then quiet moves by history score.
constexpr std::size_t killer_group = 1 + MoveHistory::Levels{}.size();
constexpr std::size_t pv_group = killer_group + 7;
constexpr std::size_t table_group = pv_group + 1;
using MoveGroups = std::array<Bitboard, table_group + 1>;

inline Bitboard legal_move_bit(Move move, Bitboard legal) {
    if (move.hole >= std::numeric_limits<Bitboard>::digits) return 0;
    return legal & (Bitboard{1} << move.hole);
}

template<class Geometry>
MoveGroups group_by_capture_count(const Board<Geometry>& board, Side side) {
    Bitboard captures = board.capturing_moves(side);
    MoveGroups groups{board.legal_moves() & ~captures};
    for (; captures; captures &= captures - 1) {
        const Move move{static_cast<std::uint8_t>(std::countr_zero(captures))};
        const int count = std::popcount(board.captures(side, move));
        groups[killer_group + count] |= Bitboard{1} << move.hole;
    }
    return groups;
}

template<class Table>
struct SearchContextFor {
    static constexpr std::uint64_t deadline_poll_interval = 64;

    SearchLimits limits;
    Table* table;
    bool periodic_deadline_checks;
    std::uint64_t nodes{};
    std::uint64_t cutoffs{};
    MoveHistory history{};

    bool deadline_reached() const {
        using Clock = std::chrono::steady_clock;
        return limits.deadline != Clock::time_point::max() && Clock::now() >= limits.deadline;
    }

    bool node_deadline_reached(bool at_root = false) const {
        return (at_root || !periodic_deadline_checks || nodes % deadline_poll_interval == 0) && deadline_reached();
    }
};

using SearchContext = SearchContextFor<TranspositionTable>;

// Siblings share the two most recent distinct quiet cutoffs at this ply.
struct SearchPly {
    std::vector<Move> line;
    std::vector<Bitboard> policy_groups; // Reuse storage between sibling nodes.
    Bitboard latest_killer{};
    Bitboard previous_killer{};

    void remember_cutoff(Bitboard move) {
        if (move == latest_killer) return;
        previous_killer = latest_killer;
        latest_killer = move;
    }
};

template<class Geometry, class Table>
std::optional<NegamaxResult> alpha_beta_search(const Board<Geometry>& board, Side side, int depth,
                                const ILeafEvaluator<Geometry>& evaluator, std::int64_t alpha,
                                std::int64_t beta, SearchContextFor<Table>& context,
                                std::span<const Move> hint, std::span<SearchPly> plies,
                                const PolicyValuePredictor<Geometry>* policy = nullptr) {
    if (context.nodes >= context.limits.node_limit || context.node_deadline_reached()) return std::nullopt;
    const bool at_root = context.nodes == 0;
    ++context.nodes;
    auto& ply = plies.front();
    auto& line = ply.line;
    line.clear();
    Bitboard remaining = board.legal_moves();
    if (remaining == 0) return NegamaxResult{board.score(side), std::nullopt};
    if (depth == 0) {
        const auto score = evaluator.evaluate_leaf(board, side, context.limits.deadline);
        if (!score) return std::nullopt;
        return NegamaxResult{*score, std::nullopt};
    }

    const auto key = PositionKey::from(board, side);
    const auto original_alpha = alpha;
    Bitboard table_move = 0;
    if (context.table) {
        const auto entry = context.table->lookup(key);
        if (entry && entry->best_move) {
            table_move = legal_move_bit(*entry->best_move, remaining);
            // A legal move can guide any depth. Scores require a matching horizon.
            if (table_move && entry->depth == depth) {
                if (auto hit = cached_reply(*context.table, *entry, board, side, depth, alpha, beta, line)) return hit;
            }
        }
    }

    NegamaxResult best{std::numeric_limits<int>::lowest(), std::nullopt};
    // Keep the lowest optimal hole at a full-window root, as in reference Negamax.
    const bool full_window_root = at_root && alpha < -Geometry::board_size && beta > Geometry::board_size;
    auto groups = full_window_root ? MoveGroups{remaining} : group_by_capture_count(board, side);
    const auto& history = context.history.levels(side);
    for (std::size_t i = 0; i < history.size(); ++i) groups[1 + i] = groups[0] & history[i];
    groups[killer_group] = groups[0] & (ply.latest_killer | ply.previous_killer);
    if (!hint.empty()) groups[pv_group] = legal_move_bit(hint.front(), remaining);
    groups[table_group] = table_move;
    // With a policy, exhaust the two hint groups first. A hint cutoff avoids inference altogether.
    const std::span<const Bitboard> classical = groups;
    auto order = policy ? classical.subspan(pv_group) : classical;
    while (remaining) {
        if (order.empty()) {
            order = classical.first(pv_group);
            if (policy_move_groups(board, side, *policy, [&] { return context.deadline_reached(); },
                                   remaining, ply.policy_groups)) {
                order = ply.policy_groups;
            }
        }
        const Bitboard group = order.back();
        order = order.first(order.size() - 1);
        for (Bitboard moves = group & remaining; moves; moves &= moves - 1) {
            if (at_root && context.deadline_reached()) return std::nullopt;
            const Move move{static_cast<std::uint8_t>(std::countr_zero(moves))};
            const Bitboard move_bit = Bitboard{1} << move.hole;
            remaining &= ~move_bit;
            auto child = board;
            const Side opponent = child.play_unchecked(side, move);
            const auto child_hint = !hint.empty() && move == hint.front() ? hint.subspan(1) : std::span<const Move>{};
            // After a higher-index hint, a lower root move may win a tie. Search
            // one point below alpha to distinguish a true tie from an upper bound.
            const bool prefer_tie = full_window_root && best.move && move.hole < best.move->hole;
            const auto child_beta = prefer_tie ? 1 - alpha : -alpha;
            const auto reply = alpha_beta_search(child, opponent, depth - 1, evaluator, -beta, child_beta,
                                                 context, child_hint, plies.subspan(1), policy);
            if (!reply) return std::nullopt;
            const int score = -reply->score;
            if (score > best.score || (prefer_tie && score == best.score)) {
                best = {score, move};
                if (score < beta && (score > alpha || prefer_tie)) {
                    line.assign(1, move);
                    const auto& continuation = plies[1].line;
                    line.insert(line.end(), continuation.begin(), continuation.end());
                }
            }
            if (best.score >= beta) {
                if (remaining) {
                    ++context.cutoffs;
                    if (groups[0] & move_bit) {
                        ply.remember_cutoff(move_bit);
                        context.history.record(side, move_bit);
                    }
                }
                break;
            }
            alpha = std::max<std::int64_t>(alpha, best.score);
        }
        if (best.score >= beta) break;
    }
    if (context.table && !context.node_deadline_reached(at_root)) {
        context.table->store({key, depth, classify_score(best.score, original_alpha, beta), best.score, best.move});
    }
    return best;
}

// Keep the raw table as the default even when the caller passes a literal nullptr.
template<class Geometry, class Table = TranspositionTable>
std::variant<AlphaBetaResult, AbortedSearch> alpha_beta_iteration(
    const Board<Geometry>& board, Side side, int depth, const ILeafEvaluator<Geometry>& evaluator,
    SearchLimits limits, int alpha, int beta, std::span<const Move> hint, std::type_identity_t<Table>* table,
    const PolicyValuePredictor<Geometry>* policy = nullptr) {
    if (depth < 0) throw std::invalid_argument("Search depth must be nonnegative");
    if (alpha >= beta) throw std::invalid_argument("Alpha must be less than beta");

    using Clock = std::chrono::steady_clock;
    const auto start = Clock::now();
    SearchContextFor<Table> context{limits, table, policy == nullptr && evaluator.supports_periodic_deadline_checks()};
    const int horizon = std::min(depth, std::popcount(board.legal_moves()));
    std::vector<SearchPly> plies(horizon + 1);
    const auto best = alpha_beta_search(board, side, horizon, evaluator, alpha, beta, context, hint, plies, policy);
    const auto finish = Clock::now();
    const auto elapsed = finish - start;
    // The final evaluation itself may have crossed the deadline.
    if (!best || finish >= limits.deadline) {
        return AbortedSearch{context.nodes, context.cutoffs, elapsed};
    }
    const auto bound = classify_score(best->score, alpha, beta);
    AlphaBetaResult result{best->score, best->move, bound, context.nodes, context.cutoffs, horizon, elapsed, {}};
    if (bound == ScoreBound::exact) result.principal_variation = std::move(plies.front().line);
    return result;
}

} // namespace detail

// Standalone fixed-depth search. Only the legal prefix of the hint affects move ordering.
template<class Geometry>
std::variant<AlphaBetaResult, AbortedSearch> alpha_beta_negamax(
    const Board<Geometry>& board, Side side, int depth, const ILeafEvaluator<Geometry>& evaluator,
    SearchLimits limits, int alpha = -Geometry::board_size - 1, int beta = Geometry::board_size + 1,
    std::span<const Move> hint = {}, const PolicyValuePredictor<Geometry>* policy = nullptr) {
    return detail::alpha_beta_iteration(board, side, depth, evaluator, limits, alpha, beta, hint, nullptr, policy);
}

// Without a search budget, an unavailable leaf estimate is an evaluation error.
template<class Geometry>
AlphaBetaResult alpha_beta_negamax(const Board<Geometry>& board, Side side, int depth,
                                   const ILeafEvaluator<Geometry>& evaluator,
                                   int alpha = -Geometry::board_size - 1, int beta = Geometry::board_size + 1) {
    auto result = alpha_beta_negamax(board, side, depth, evaluator, SearchLimits{}, alpha, beta);
    if (auto* completed = std::get_if<AlphaBetaResult>(&result)) return std::move(*completed);
    throw std::runtime_error("Alpha-beta could not evaluate a leaf");
}

} // namespace pretahovana
