#pragma once

#include <neural/inference/policy_value_predictor.hpp>
#include <players/player_factory.hpp>
#include <search/alphabeta/alpha_beta_options.hpp>
#include <search/mcts/mcts_options.hpp>

#include <filesystem>

namespace pretahovana::cli {

struct NeuralOptions {
    std::filesystem::path model;
    std::optional<std::string> device;
    std::optional<bool> policy_ordering;
};

struct LoadedModel {
    std::shared_ptr<const PolicyValuePredictor<>> predictor;
    std::string device;
};

#ifdef PRETAHOVANA_NEURAL_PLAYERS
inline constexpr std::string_view neural_help =
    "\nNeural players: neural-policy, neural-value, neural-alphabeta, neural-mcts. "
    "Use --model FILE [--device auto|cpu|cuda] [--policy-ordering on|off (neural-alphabeta)].";

inline bool is_neural_player(std::string_view name) {
    return name == "neural-policy" || name == "neural-value" || name == "neural-alphabeta" ||
           name == "neural-mcts";
}

inline bool parse_neural_option(std::string_view key, std::string_view value,
                                NeuralOptions& options) {
    if (key == "--model")
        options.model = value;
    else if (key == "--device")
        options.device = value;
    else if (key == "--policy-ordering") {
        if (value != "on" && value != "off")
            throw std::invalid_argument("Expected --policy-ordering on or off");
        options.policy_ordering = value == "on";
    } else
        return false;
    return true;
}

inline void validate_neural_options(const NeuralOptions& options, std::string_view a,
                                    std::string_view b = {}) {
    if ((!options.model.empty() || options.device) && !is_neural_player(a) && !is_neural_player(b))
        throw std::invalid_argument("--model and --device require a neural player");
    if (options.policy_ordering.has_value() && a != "neural-alphabeta" && b != "neural-alphabeta")
        throw std::invalid_argument("--policy-ordering requires neural-alphabeta");
}

LoadedModel load_neural_model(const NeuralOptions& options);
PlayerFactory neural_player_factory(std::string_view name, const LoadedModel& model,
                                    AlphaBetaOptions search, bool policy_ordering,
                                    const std::optional<MctsOptions>& mcts);
#else
inline constexpr std::string_view neural_help{};
inline bool is_neural_player(std::string_view) {
    return false;
}
inline bool parse_neural_option(std::string_view, std::string_view, NeuralOptions&) {
    return false;
}
#endif

} // namespace pretahovana::cli
