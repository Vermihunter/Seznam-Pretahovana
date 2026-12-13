#include <cli/common/command_output.hpp>
#include <cli/offline/offline_players.hpp>
#include <cli/offline/offline_report.hpp>
#include <cli/runners.hpp>
#include <tournament/parallel_tournament.hpp>

#include <iostream>

namespace {
using namespace pretahovana;

void usage(std::ostream& out) {
    out << "tournament" << cli::offline_player_help
        << " [--games N] [--seed N] [--threads N] [--move-time-ms N] [--output FILE]"
        << cli::llm_help << cli::neural_help << '\n';
}

struct Options {
    cli::OfflinePlayerOptions players;
    std::uint32_t games = 2, seed = 42, threads = 1;
    std::optional<std::chrono::nanoseconds> budget;
    std::optional<std::string> output;
};

Options parse(int argc, char** argv) {
    Options opts;
    cli::read_options(argc, argv, [&](std::string_view key, std::string_view value) {
        if (opts.players.parse(key, value))
            return;
        if (key == "--games")
            opts.games = cli::unsigned_number(key, value);
        else if (key == "--seed")
            opts.seed = cli::unsigned_number(key, value);
        else if (key == "--threads")
            opts.threads = cli::unsigned_number(key, value);
        else if (key == "--move-time-ms")
            opts.budget = std::chrono::milliseconds(cli::unsigned_number(key, value));
        else if (key == "--output")
            opts.output = value;
        else
            throw std::invalid_argument("Unknown option: " + std::string(key));
    });
    if (!opts.games || opts.games % 2)
        throw std::invalid_argument("--games requires a positive even count");
    if (!opts.threads)
        throw std::invalid_argument("--threads requires a positive count");
    return opts;
}
} // namespace

// Run the tournament command and report its exit status.
int pretahovana::apps::run_tournament(int argc, char** argv) {
    if (pretahovana::cli::help_requested(argc, argv)) {
        usage(std::cout);
        return 0;
    }
    try {
        const auto opts = parse(argc, argv);
        const auto [a, b] = cli::prepare_offline_players(opts.players, opts.seed);
        const auto games = run_parallel_pairs(opts.games, opts.threads, [&](std::size_t pair) {
            const auto seed = opts.seed + static_cast<std::uint32_t>(pair);
            auto player_a = a.make(seed);
            auto player_b = b.make(seed);
            return run_paired_tournament(*player_a, *player_b, 2, seed, opts.budget);
        });
        const TournamentConfig config{opts.seed, a.config, b.config, opts.budget, opts.threads};
        const auto report = export_tournament(config, games);
        if (opts.output) {
            cli::write_report(*opts.output, report);
        } else {
            std::cout << report << '\n';
        }
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        usage(std::cerr);
        return 1;
    }
    return 0;
}
