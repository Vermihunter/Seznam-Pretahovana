#pragma once

#include <cli/common/alpha_beta_options.hpp>
#include <cli/common/player_names.hpp>
#include <cli/neural/neural_player_options.hpp>
#include <config/mcts_config.hpp>
#include <evaluation/weighted_evaluator.hpp>
#include <http/client/client.hpp>
#include <players/classical/alpha_beta_player.hpp>
#include <players/classical/greedy_player.hpp>
#include <players/classical/mcts_player.hpp>
#include <players/classical/random_player.hpp>
#include <players/classical/score_player.hpp>
#include <players/classical/win_proof_player.hpp>
#include <players/player_factory.hpp>

#include <charconv>
#include <string_view>

namespace pretahovana::cli {

inline int positive_integer(std::string_view option, std::string_view text, int max) {
    int value{};
    const auto end = text.data() + text.size();
    const auto [pos, error] = std::from_chars(text.data(), end, value);
    if (error != std::errc{} || pos != end || value < 1 || value > max) {
        throw std::invalid_argument("Invalid value for " + std::string(option));
    }
    return value;
}

struct RemotePlayerOptions {
    std::string name = "greedy";
    AlphaBetaOptions search;
    NeuralOptions neural;
    std::filesystem::path mcts_config = default_mcts_config_path();
};

inline bool is_vulnerability_player(std::string_view name) {
    return name == "alpha-beta-vulnerability" || name == "alpha-beta-vulnerability-reuse";
}

// Both remote executables accept the same connection and player options.
inline bool parse_remote_option(std::string_view key, std::string_view value,
                                http::ClientConfig& client, RemotePlayerOptions& player) {
    if (parse_neural_option(key, value, player.neural))
        return true;
    if (parse_alpha_beta_option(key, value, player.search))
        return true;
    if (key == "--url")
        client.base_url = value;
    else if (key == "--concurrency")
        client.concurrency = positive_integer(key, value, 20);
    else if (key == "--mcts-config")
        player.mcts_config = value;
    else if (key == "--player") {
        if (!is_classical_player(value) && value != "alpha-beta-vulnerability-reuse" &&
            !is_neural_player(value)) {
            throw std::invalid_argument(
                "Expected --player greedy, random, alpha-beta, alpha-beta-vulnerability, "
                "alpha-beta-vulnerability-reuse, alpha-beta-proof, alpha-beta-score or mcts");
        }
        player.name = value;
    } else {
        return false;
    }
    return true;
}

inline PlayerFactory player_factory(const RemotePlayerOptions& options) {
    const auto& player = options.name;
    const auto& search = options.search;
#ifdef PRETAHOVANA_NEURAL_PLAYERS
    validate_neural_options(options.neural, player);
    if (is_neural_player(player)) {
        const auto model = load_neural_model(options.neural);
        std::optional<MctsOptions> mcts;
        if (player == "neural-mcts")
            mcts = load_mcts_options(options.mcts_config);
        return neural_player_factory(player, model, search,
                                     options.neural.policy_ordering.value_or(false), mcts);
    }
#endif
    if (player == "mcts") {
        const auto mcts = load_mcts_options(options.mcts_config);
        return [mcts, limit = search.node_limit] {
            return std::make_unique<MctsPlayer<>>(mcts, limit);
        };
    }
    if (player == "alpha-beta")
        return [search] { return std::make_unique<AlphaBetaPlayer<>>(search); };
    if (player == "alpha-beta-score")
        return [search] { return std::make_unique<ScorePlayer>(search); };
    if (player == "alpha-beta-proof")
        return [search] { return std::make_unique<WinProofPlayer>(search); };
    if (is_vulnerability_player(player)) {
        auto settings = search;
        settings.reuse_table_between_moves = player == "alpha-beta-vulnerability-reuse";
        return [settings] {
            using Player = AlphaBetaPlayer<CompetitionGeometry, WeightedEvaluator<>>;
            return std::make_unique<Player>(
                settings, WeightedEvaluator<>({.material = 1, .vulnerability = 1}));
        };
    }
    if (player == "random")
        return [] { return std::make_unique<RandomPlayer<>>(std::random_device{}()); };
    return [] { return std::make_unique<GreedyPlayer<>>(); };
}

} // namespace pretahovana::cli
