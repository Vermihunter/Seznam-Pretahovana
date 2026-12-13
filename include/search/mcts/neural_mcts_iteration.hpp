#pragma once

#include <search/mcts/mcts_iteration_result.hpp>
#include <search/mcts/neural_node_evaluation.hpp>
#include <search/mcts/puct_selection.hpp>

namespace pretahovana {

// Initialize root priors, then back up exactly one child visit per completed simulation.
template<class Geometry>
MctsIterationResult run_neural_mcts_iteration(MctsNodePool<Geometry>& tree, std::vector<MctsNodeId>& path,
                                              double exploration, const PolicyValuePredictor<Geometry>& model,
                                              const typename PolicyValuePredictor<Geometry>::ShouldStop& stop,
                                              const std::array<double, Geometry::board_size>* root_priors = nullptr) {
    path.assign(1, 0);
    while (!stop()) {
        auto& node = tree[path.back()];
        if (node.board.is_terminal()) {
            // Terminal leaves have an exact reward even without a model prediction.
            return complete_mcts_iteration(tree, path, NormalizedStoneMarginReward{}(node.board, node.to_move));
        }

        // Interrupted inference leaves visits and rewards untouched.
        if (!detail::evaluate_neural_node(node, model, stop) || stop()) {
            return MctsIterationResult::aborted;
        }

        if (path.size() > 1 && node.visits == 0) {
            // The root initializes priors; the first unvisited descendant supplies the value.
            return complete_mcts_iteration(tree, path, node.prediction->value);
        }

        const auto& priors = node.id == 0 && root_priors ? *root_priors : node.prediction->priors;
        path.push_back(detail::select_or_expand_puct(tree, node.id, exploration, priors));
    }
    return MctsIterationResult::aborted;
}

} // namespace pretahovana
