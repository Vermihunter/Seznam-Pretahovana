#pragma once

#include <cli/common/alpha_beta_options.hpp>
#include <cli/common/player_names.hpp>
#include <cli/neural/neural_player_options.hpp>
#include <cli/offline/llm_player_options.hpp>
#include <config/mcts_config.hpp>
#include <players/classical/alpha_beta_player.hpp>
#include <players/classical/greedy_player.hpp>
#include <players/classical/mcts_player.hpp>
#include <players/classical/random_player.hpp>
#include <players/classical/score_player.hpp>
#include <players/classical/win_proof_player.hpp>
#include <tournament/reporting/tournament_export.hpp>

namespace pretahovana::cli {

inline constexpr std::string_view offline_player_help =
    " [--player-a random|greedy|alpha-beta|alpha-beta-vulnerability|alpha-beta-proof|alpha-beta-score|mcts|llm] [--player-b random|greedy|alpha-beta|alpha-beta-vulnerability|alpha-beta-proof|alpha-beta-score|mcts|llm]"
    " [--mcts-config FILE] [--max-depth N] [--endgame-empties N] [--node-limit N]";

struct PlayerSeat {
    std::string type;
    LlmSeatOptions llm;
};

struct OfflinePlayerOptions {
    PlayerSeat a{"random"}, b{"greedy"};
    AlphaBetaOptions search;
    NeuralOptions neural;
    std::filesystem::path mcts_config = default_mcts_config_path();

    bool parse(std::string_view key, std::string_view value) {
        if (parse_neural_option(key, value, neural) || parse_alpha_beta_option(key, value, search))
            return true;
        if (key.starts_with("--llm-a-"))
            return a.llm.parse(key.substr(8), value);
        if (key.starts_with("--llm-b-"))
            return b.llm.parse(key.substr(8), value);
        if (key == "--mcts-config") {
            mcts_config = value;
            return true;
        }
        if (key != "--player-a" && key != "--player-b")
            return false;
        if (!is_classical_player(value) && value != "llm" && !is_neural_player(value)) {
            throw std::invalid_argument("Unknown player: " + std::string(value));
        }
        (key == "--player-a" ? a : b).type = value;
        return true;
    }
};

// The factory owns immutable settings. Each opening pair gets a fresh player and provider.
struct ConfiguredPlayer {
    TournamentPlayerConfig config;
    std::function<std::unique_ptr<IPlayer<>>(std::uint32_t)> make;
};

inline std::pair<ConfiguredPlayer, ConfiguredPlayer>
prepare_offline_players(const OfflinePlayerOptions& options, std::uint32_t seed) {
    const auto uses = [&](std::string_view type) {
        return options.a.type == type || options.b.type == type;
    };
    std::optional<MctsOptions> mcts;
    if (uses("mcts") || uses("neural-mcts"))
        mcts = load_mcts_options(options.mcts_config);
#ifdef PRETAHOVANA_NEURAL_PLAYERS
    validate_neural_options(options.neural, options.a.type, options.b.type);
    LoadedModel model;
    if (is_neural_player(options.a.type) || is_neural_player(options.b.type))
        model = load_neural_model(options.neural);
#endif

    auto prepare = [&](const PlayerSeat& seat, std::uint32_t offset) -> ConfiguredPlayer {
        TournamentPlayerConfig config{seat.type};
        config.node_limit = options.search.node_limit;
        if (seat.type == "llm") {
            const auto provider = seat.llm.provider_config();
            const auto budget = seat.llm.budget.value_or(http::Timeouts{}.total);
            config.llm = TournamentLlmConfig{
                provider.provider == llm::ProviderKind::ollama ? "ollama" : "openai",
                provider.model,
                provider.endpoint,
                budget,
                std::string(llm::rules_prompt_version),
                provider.pricing};
            return {config, [provider, budget, limit = config.node_limit](std::uint32_t) {
                        http::Timeouts timeouts;
                        timeouts.total = std::max(budget, std::chrono::milliseconds{1});
                        return std::make_unique<llm::LLMPlayer<>>(
                            llm::make_provider(provider, timeouts), provider.model, budget, limit);
                    }};
        }
        if (seat.llm.specified())
            throw std::invalid_argument(std::string("LLM configuration requires --player-") +
                                        (offset == 0 ? "a" : "b") + " llm");
        if (seat.type == "random") {
            config.seed = seed + offset;
            return {config, [offset](std::uint32_t pair_seed) {
                        return std::make_unique<RandomPlayer<>>(pair_seed + offset);
                    }};
        }
        if (seat.type == "greedy")
            return {config, [](std::uint32_t) { return std::make_unique<GreedyPlayer<>>(); }};
        if (seat.type == "alpha-beta") {
            config.search = options.search;
            return {config, [search = options.search](std::uint32_t) {
                        return std::make_unique<AlphaBetaPlayer<>>(search);
                    }};
        }
        if (seat.type == "alpha-beta-score") {
            config.search = options.search;
            return {config, [search = options.search](std::uint32_t) {
                        return std::make_unique<ScorePlayer>(search);
                    }};
        }
        if (seat.type == "alpha-beta-proof") {
            config.search = options.search;
            return {config, [search = options.search](std::uint32_t) {
                        return std::make_unique<WinProofPlayer>(search);
                    }};
        }
        if (seat.type == "alpha-beta-vulnerability") {
            config.search = options.search;
            return {config, [search = options.search](std::uint32_t) {
                        using Player = AlphaBetaPlayer<CompetitionGeometry, WeightedEvaluator<>>;
                        return std::make_unique<Player>(
                            search, WeightedEvaluator<>({.material = 1, .vulnerability = 1}));
                    }};
        }
        if (seat.type == "mcts") {
            config.seed = mcts->seed;
#ifdef PRETAHOVANA_NEURAL_PLAYERS
            if (model.predictor)
                config.mcts = mcts;
#endif
            return {config, [settings = *mcts, limit = config.node_limit](std::uint32_t) {
                        return std::make_unique<MctsPlayer<>>(settings, limit);
                    }};
        }
#ifdef PRETAHOVANA_NEURAL_PLAYERS
        if (is_neural_player(seat.type)) {
            const bool ordering = options.neural.policy_ordering.value_or(false);
            config.model = TournamentModelConfig{options.neural.model.string(),
                                                 std::string(model.predictor->model_id()),
                                                 model.device, ordering};
            if (seat.type == "neural-alphabeta")
                config.search = options.search;
            if (seat.type == "neural-mcts")
                config.mcts = mcts;
            auto make = neural_player_factory(seat.type, model, options.search, ordering, mcts);
            return {config, [make](std::uint32_t) { return make(); }};
        }
#endif
        throw std::invalid_argument("Unknown player: " + seat.type);
    };
    return {prepare(options.a, 0), prepare(options.b, 1)};
}

} // namespace pretahovana::cli
