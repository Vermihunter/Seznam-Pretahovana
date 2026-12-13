#pragma once

#include <search/mcts/mcts_iteration.hpp>
#include <neural/inference/policy_value_predictor.hpp>

namespace pretahovana::detail {

// Keep the value and priors together so revisiting or rerooting a node costs no inference.
template<class Geometry>
bool evaluate_neural_node(MctsNode<Geometry>& node, const PolicyValuePredictor<Geometry>& model,
                          const typename PolicyValuePredictor<Geometry>::ShouldStop& stop) {
    if (node.prediction) return true;
    std::optional<PolicyValuePrediction<Geometry>> prediction;
    try {
        prediction = model.predict({node.board, node.to_move}, stop);
    } catch (const std::exception&) {
        return false;
    }
    if (!prediction || !is_valid_mcts_reward(prediction->value)) return false;
    try {
        validate_move_probabilities(node.board, prediction->priors);
    } catch (const std::invalid_argument&) {
        for (std::uint8_t hole = 0; hole < Geometry::board_size; ++hole) {
            prediction->priors[hole] = node.action_prior(Move{hole});
        }
    }
    node.prediction = std::make_shared<const PolicyValuePrediction<Geometry>>(std::move(*prediction));
    return true;
}

// Compare existing children and unexplored moves with the same PUCT formula.
// Equal scores keep an existing child first, then the lowest unexplored hole.
template<class Geometry>
MctsNodeId select_or_expand_puct(MctsNodePool<Geometry>& tree, MctsNodeId id, double exploration,
                                 const std::array<double, Geometry::board_size>& priors) {
    const auto& parent = tree[id];
    double best_score = -std::numeric_limits<double>::infinity();
    std::optional<MctsNodeId> best_child;
    for (const auto child_id : parent.children) {
        const auto& child = tree[child_id];
        const double score = puct_score(parent.visits, child, exploration, priors[child.incoming_move->hole]);
        if (score > best_score) {
            best_score = score;
            best_child = child_id;
        }
    }
    std::optional<Move> best_new_move;
    for (auto holes = parent.unexpanded_moves; holes; holes &= holes - 1) {
        const auto hole = static_cast<std::uint8_t>(std::countr_zero(holes));
        const double score = puct_action_score(parent.visits, 0, 0.0, exploration, priors[hole]);
        if (score > best_score) {
            best_score = score;
            best_new_move = Move{hole};
        }
    }
    if (best_new_move) return append_mcts_child(tree, id, *best_new_move);
    return best_child.value();
}

} // namespace pretahovana::detail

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
            backpropagate(tree, path, NormalizedStoneMarginReward{}(node.board, node.to_move));
            return MctsIterationResult::completed;
        }
        if (!detail::evaluate_neural_node(node, model, stop) || stop()) break;
        if (path.size() > 1 && node.visits == 0) {
            backpropagate(tree, path, node.prediction->value);
            return MctsIterationResult::completed;
        }
        const auto& priors = node.id == 0 && root_priors ? *root_priors : node.prediction->priors;
        path.push_back(detail::select_or_expand_puct(tree, node.id, exploration, priors));
    }
    return MctsIterationResult::aborted;
}

} // namespace pretahovana
