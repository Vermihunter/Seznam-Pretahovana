#include <cli/neural/neural_player_options.hpp>
#include <evaluation/neural/neural_leaf_evaluator.hpp>
#include <neural/inference/device.hpp>
#include <neural/inference/torch_policy_value_predictor.hpp>
#include <players/neural/neural_mcts_player.hpp>
#include <players/neural/neural_policy_player.hpp>
#include <players/neural/neural_value_player.hpp>

namespace pretahovana::cli {

LoadedModel load_neural_model(const NeuralOptions& options) {
    if (options.model.empty())
        throw std::invalid_argument("A neural player requires --model FILE");
    const auto device = neural::select_device(options.device.value_or("auto"));
    return {neural::load_policy_value_predictor<>(options.model, device), device.str()};
}

PlayerFactory neural_player_factory(std::string_view name, const LoadedModel& model,
                                    AlphaBetaOptions search, bool policy_ordering,
                                    const std::optional<MctsOptions>& mcts) {
    const auto predictor = model.predictor;
    if (name == "neural-policy") {
        return [predictor, limit = search.node_limit] {
            return std::make_unique<NeuralPolicyPlayer<>>(predictor, limit);
        };
    }
    if (name == "neural-value") {
        return [predictor, limit = search.node_limit] {
            return std::make_unique<NeuralValuePlayer<>>(predictor, limit);
        };
    }
    if (name == "neural-alphabeta") {
        return [predictor, search, policy_ordering] {
            using Player = AlphaBetaPlayer<CompetitionGeometry, NeuralLeafEvaluator<>>;
            return std::make_unique<Player>(search, NeuralLeafEvaluator<>(predictor),
                                            policy_ordering ? predictor : nullptr);
        };
    }
    if (name == "neural-mcts") {
        return [predictor, options = mcts.value(), limit = search.node_limit] {
            return std::make_unique<NeuralMctsPlayer<>>(options, predictor, limit);
        };
    }
    throw std::invalid_argument("Unknown neural player: " + std::string(name));
}

} // namespace pretahovana::cli
