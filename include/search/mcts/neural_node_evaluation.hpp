#pragma once

#include <core/move_probabilities.hpp>
#include <neural/inference/policy_value_predictor.hpp>
#include <search/mcts/mcts_node.hpp>

namespace pretahovana::detail {

// Keep the value and priors together so revisiting or rerooting a node costs no inference.
template <class Geometry>
bool evaluate_neural_node(MctsNode<Geometry>& node, const PolicyValuePredictor<Geometry>& model,
                          const typename PolicyValuePredictor<Geometry>::ShouldStop& stop) {
    if (node.prediction) {
        return true;
    }

    std::optional<PolicyValuePrediction<Geometry>> prediction;
    try {
        prediction = model.predict({node.board, node.to_move}, stop);
    } catch (const std::exception&) {
        return false;
    }

    // A missing or invalid value cannot contribute a visit.
    if (!prediction || !is_valid_mcts_reward(prediction->value)) {
        return false;
    }

    try {
        validate_move_probabilities(node.board, prediction->priors);
    } catch (const std::invalid_argument&) {
        // Keep the valid value and use uniform legal priors for selection.
        for (std::uint8_t hole = 0; hole < Geometry::board_size; ++hole) {
            prediction->priors[hole] = node.action_prior(Move{hole});
        }
    }

    node.prediction =
        std::make_shared<const PolicyValuePrediction<Geometry>>(std::move(*prediction));
    return true;
}

} // namespace pretahovana::detail
