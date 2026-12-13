#pragma once

#include <search/alphabeta/alpha_beta_options.hpp>
#include <search/alphabeta/iterative_deepening.hpp>
#include <evaluation/material_evaluator.hpp>
#include <memory>
#include <utility>

namespace pretahovana {

// Each player owns its evaluator. Search work and counters are local to one move.
template<class Geometry = CompetitionGeometry, class Evaluator = MaterialEvaluator<Geometry>>
class AlphaBetaPlayer final : public IPlayer<Geometry> {
public:
    explicit AlphaBetaPlayer(AlphaBetaOptions options = {}, Evaluator evaluator = {},
                             std::shared_ptr<const PolicyValuePredictor<Geometry>> ordering_policy = {})
        : options_(options), evaluator_(std::move(evaluator)), ordering_policy_(std::move(ordering_policy)) {
        options_.validate();
    }

    SearchResult choose_move(const Board<Geometry>& board, Side side, SearchLimits limits) override {
        limits.node_limit = std::min(limits.node_limit, options_.node_limit);
        limits.reserve_return_time(std::chrono::steady_clock::now());
        const int empty = std::popcount(board.legal_moves());
        const int target_depth = empty <= options_.endgame_empties ? empty : options_.max_depth;
        const auto search = iterative_deepening(board, side, evaluator_, limits, target_depth, options_.table_bytes,
                                                ordering_policy_.get());
        const auto exact_score = search.completed_depth == empty ? search.score : std::nullopt;
        return {search.move, search.nodes_visited, search.elapsed, search.cutoffs, search.completed_depth, exact_score};
    }

private:
    AlphaBetaOptions options_;
    Evaluator evaluator_;
    std::shared_ptr<const PolicyValuePredictor<Geometry>> ordering_policy_;
};

} // namespace pretahovana
