#include "../alpha_beta_options.hpp"
#include "../neural_player_options.hpp"
#include <config/mcts_config.hpp>
#include <core/alpha_beta_player.hpp>
#include <core/greedy_player.hpp>
#include <core/mcts_player.hpp>
#include <core/parallel_tournament.hpp>
#include <core/tournament_export.hpp>

#include <charconv>
#include <fstream>
#include <iostream>
#include <set>
#include <string_view>

namespace {
using namespace pretahovana;
constexpr std::string_view usage =
    "tournament [--player-a random|greedy|alpha-beta|mcts] [--player-b random|greedy|alpha-beta|mcts] [--games N] "
    "[--mcts-config FILE] "
    "[--seed N] [--threads N] [--move-time-ms N] [--max-depth N] [--endgame-empties N] [--node-limit N] [--output FILE]";

struct Options {
    AlphaBetaOptions search;
    cli::NeuralOptions neural;
    std::filesystem::path mcts_config = default_mcts_config_path();
    std::string a = "random", b = "greedy";
    std::uint32_t games = 2, seed = 42, threads = 1;
    std::optional<std::chrono::nanoseconds> budget;
    std::optional<std::string> output;
};

std::uint32_t number(std::string_view option, std::string_view value) {
    std::uint32_t n{};
    const auto end = value.data() + value.size();
    const auto [pos, error] = std::from_chars(value.data(), end, n);
    if (error != std::errc{} || pos != end)
        throw std::invalid_argument("Invalid number for " + std::string(option));
    return n;
}

Options parse(int argc, char** argv) {
    Options opts;
    std::set<std::string_view> seen;
    for (int i = 1; i < argc; ++i) {
        const std::string_view key = argv[i];
        if (!seen.insert(key).second)
            throw std::invalid_argument("Duplicate option: " + std::string(key));
        if (++i == argc || std::string_view(argv[i]).starts_with("--") || !*argv[i])
            throw std::invalid_argument("Missing value for " + std::string(key));
        const std::string_view value = argv[i];
        if (cli::parse_neural_option(key, value, opts.neural)) continue;
        if (cli::parse_alpha_beta_option(key, value, opts.search)) continue;
        if (key == "--player-a" || key == "--player-b") {
            if (value != "random" && value != "greedy" && value != "alpha-beta" && value != "mcts" && !cli::is_neural_player(value))
                throw std::invalid_argument("Unknown player: " + std::string(value));
            (key == "--player-a" ? opts.a : opts.b) = value;
        } else if (key == "--mcts-config") {
            opts.mcts_config = value;
        } else if (key == "--games") {
            opts.games = number(key, value);
        } else if (key == "--seed") {
            opts.seed = number(key, value);
        } else if (key == "--threads") {
            opts.threads = number(key, value);
        } else if (key == "--move-time-ms") {
            opts.budget = std::chrono::milliseconds(number(key, value));
        } else if (key == "--output") {
            opts.output = value;
        } else {
            throw std::invalid_argument("Unknown option: " + std::string(key));
        }
    }
    if (!opts.games || opts.games % 2)
        throw std::invalid_argument("--games requires a positive even count");
    if (!opts.threads)
        throw std::invalid_argument("--threads requires a positive count");
    return opts;
}

// Each opening pair owns its players. Workers share only immutable configuration and model weights.
using SeededFactory = std::function<std::unique_ptr<IPlayer<>>(std::uint32_t)>;
SeededFactory factory(std::string_view type, std::uint32_t offset, const Options& opts,
                      const std::optional<MctsOptions>& mcts, const cli::LoadedModel& model) {
#ifdef PRETAHOVANA_NEURAL_PLAYERS
    if (cli::is_neural_player(type)) {
        auto make = cli::neural_player_factory(type, model, opts.search, opts.neural.policy_ordering.value_or(false), mcts);
        return [make](std::uint32_t) { return make(); };
    }
#endif
    if (type == "random") return [offset](std::uint32_t seed) { return std::make_unique<RandomPlayer<>>(seed + offset); };
    if (type == "greedy") return [](std::uint32_t) { return std::make_unique<GreedyPlayer<>>(); };
    if (type == "alpha-beta")
        return [search = opts.search](std::uint32_t) { return std::make_unique<AlphaBetaPlayer<>>(search); };
    return [options = mcts.value(), limit = opts.search.node_limit](std::uint32_t) {
        return std::make_unique<MctsPlayer<>>(options, limit);
    };
}

TournamentPlayerConfig describe(const std::string& type, std::uint32_t offset, const Options& opts,
                                const std::optional<MctsOptions>& mcts, const cli::LoadedModel& model) {
    TournamentPlayerConfig config{type};
    config.node_limit = opts.search.node_limit;
    if (type == "random") config.seed = opts.seed + offset;
    if (type == "mcts") config.seed = mcts->seed;
    if (type == "alpha-beta" || type == "neural-alphabeta") config.search = opts.search;
    if (cli::is_neural_player(type)) {
        config.model = TournamentModelConfig{opts.neural.model.string(), std::string(model.predictor->model_id()),
                                             model.device, opts.neural.policy_ordering.value_or(false)};
    }
    if (model.predictor && (type == "mcts" || type == "neural-mcts")) {
        config.mcts = mcts;
    }
    return config;
}
}

int main(int argc, char** argv) {
    if (argc == 2 && std::string_view(argv[1]) == "--help") {
        std::cout << usage << cli::neural_help << '\n';
        return 0;
    }
    try {
        const auto opts = parse(argc, argv);
        std::optional<MctsOptions> mcts;
        if (opts.a == "mcts" || opts.b == "mcts" || opts.a == "neural-mcts" || opts.b == "neural-mcts")
            mcts = load_mcts_options(opts.mcts_config);
        cli::LoadedModel model;
#ifdef PRETAHOVANA_NEURAL_PLAYERS
        cli::validate_neural_options(opts.neural, opts.a, opts.b);
        if (cli::is_neural_player(opts.a) || cli::is_neural_player(opts.b)) model = cli::load_neural_model(opts.neural);
#endif
        const auto make_a = factory(opts.a, 0, opts, mcts, model);
        const auto make_b = factory(opts.b, 1, opts, mcts, model);
        const auto games = run_parallel_pairs(opts.games, opts.threads, [&](std::size_t pair) {
            const auto seed = opts.seed + static_cast<std::uint32_t>(pair);
            auto a = make_a(seed);
            auto b = make_b(seed);
            return run_paired_tournament(*a, *b, 2, seed, opts.budget);
        });
        TournamentConfig config{opts.seed, describe(opts.a, 0, opts, mcts, model), describe(opts.b, 1, opts, mcts, model),
                                opts.budget, opts.threads};
        const auto report = export_tournament(config, games);
        if (opts.output) {
            std::ofstream file(*opts.output);
            file << report << '\n';
            file.close();
            if (!file) throw std::runtime_error("Cannot write " + *opts.output);
        } else {
            std::cout << report << '\n';
        }
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n' << usage << cli::neural_help << '\n';
        return 1;
    }
}
