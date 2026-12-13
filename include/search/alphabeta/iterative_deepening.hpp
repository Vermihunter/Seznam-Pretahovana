#pragma once

#include <search/alphabeta/alpha_beta.hpp>

namespace pretahovana {

struct IterativeDeepeningResult {
    std::optional<Move> move; // Lowest legal hole until the first iteration completes.
    std::optional<int> score; // Empty if only the fallback is available.
    int completed_depth{};
    std::uint64_t nodes_visited{}; // Totals include the interrupted iteration.
    std::uint64_t cutoffs{};
    std::chrono::steady_clock::duration elapsed{};
    std::vector<Move> principal_variation; // Only replaced when a deeper iteration finishes.
};

// Search one ply deeper per iteration, sharing one deadline and one node budget.
template<class Geometry>
IterativeDeepeningResult iterative_deepening(const Board<Geometry>& board, Side side,
                                            const ILeafEvaluator<Geometry>& evaluator, SearchLimits limits,
                                            int max_depth = Geometry::board_size, std::size_t table_bytes = 0,
                                            const PolicyValuePredictor<Geometry>* policy = nullptr) {
    using Clock = std::chrono::steady_clock;
    const auto start = Clock::now();
    IterativeDeepeningResult result;
    const Bitboard legal = board.legal_moves();
    if (legal == 0) {
        result.score = board.score(side);
        result.elapsed = Clock::now() - start;
        return result;
    }
    result.move = Move{static_cast<std::uint8_t>(std::countr_zero(legal))};
    const int target_depth = std::min(max_depth, std::popcount(legal));
    // One root and evaluator per table. Within this search, occupancy also fixes
    // the absolute side to move, including for asymmetric custom evaluators.
    if (target_depth <= 0 || !limits.node_limit || Clock::now() >= limits.deadline) {
        result.elapsed = Clock::now() - start;
        return result;
    }
    TranspositionTable table(table_bytes);
    for (int depth = 1; depth <= target_depth && limits.node_limit > 0; ++depth) {
        auto iteration = detail::alpha_beta_iteration(board, side, depth, evaluator, limits,
            -Geometry::board_size - 1, Geometry::board_size + 1, result.principal_variation,
            table.slot_count() ? &table : nullptr, policy);
        if (const auto* aborted = std::get_if<AbortedSearch>(&iteration)) {
            result.nodes_visited += aborted->nodes_visited;
            result.cutoffs += aborted->cutoffs;
            break;
        }

        auto& complete = std::get<AlphaBetaResult>(iteration);
        result.move = complete.move;
        result.score = complete.score;
        result.principal_variation = std::move(complete.principal_variation);
        result.completed_depth = depth;
        result.nodes_visited += complete.nodes_visited;
        result.cutoffs += complete.cutoffs;
        limits.node_limit -= complete.nodes_visited;
    }
    result.elapsed = Clock::now() - start;
    return result;
}

} // namespace pretahovana
