#pragma once

#include <core/alpha_beta_options.hpp>
#include <core/iterative_deepening.hpp>
#include <core/material_evaluator.hpp>
#include <utility>

namespace pretahovana {

// Each player owns its evaluator. Search work and counters are local to one move.
template<class Geometry = CompetitionGeometry, class Evaluator = MaterialEvaluator<Geometry>>
class AlphaBetaPlayer final : public IPlayer<Geometry> {
public:
    explicit AlphaBetaPlayer(AlphaBetaOptions options = {}, Evaluator evaluator = {})
        : options_(options), evaluator_(std::move(evaluator)) {
        if (options_.max_depth < 1) throw std::invalid_argument("Search depth must be positive");
        if (options_.endgame_empties < 0) throw std::invalid_argument("Endgame threshold must be nonnegative");
    }

    SearchResult choose_move(const Board<Geometry>& board, Side side, SearchLimits limits) override {
        limits.node_limit = std::min(limits.node_limit, options_.node_limit);
        // Leave time to unwind and return the move before the caller's hard deadline.
        using Clock = std::chrono::steady_clock;
        const auto now = Clock::now();
        if (limits.deadline != Clock::time_point::max() && limits.deadline > now) {
            const Clock::duration reserve = std::chrono::milliseconds(1);
            limits.deadline -= std::min(reserve, (limits.deadline - now) / 10);
        }
        const int empty = std::popcount(board.legal_moves());
        const int target_depth = empty <= options_.endgame_empties ? empty : options_.max_depth;
        const auto search = iterative_deepening(board, side, evaluator_, limits, target_depth, options_.table_bytes);
        const auto exact_score = search.completed_depth == empty ? search.score : std::nullopt;
        return {search.move, search.nodes_visited, search.elapsed, search.cutoffs, search.completed_depth, exact_score};
    }

private:
    AlphaBetaOptions options_;
    Evaluator evaluator_;
};

} // namespace pretahovana
