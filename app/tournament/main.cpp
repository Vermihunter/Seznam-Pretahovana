#include <core/greedy_player.hpp>
#include <core/parallel_tournament.hpp>
#include <core/tournament_export.hpp>

#include <charconv>
#include <fstream>
#include <iostream>
#include <set>
#include <string_view>
#include <variant>

namespace {
using namespace pretahovana;
constexpr std::string_view usage =
    "tournament [--player-a random|greedy] [--player-b random|greedy] [--games N] "
    "[--seed N] [--threads N] [--move-time-ms N] [--output FILE]";

struct Options {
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
        if (key == "--player-a" || key == "--player-b") {
            if (value != "random" && value != "greedy")
                throw std::invalid_argument("Unknown player: " + std::string(value));
            (key == "--player-a" ? opts.a : opts.b) = value;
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

// Select the concrete factory once before workers start.
auto factory(std::string_view type, std::uint32_t offset) {
    auto random = [offset](std::uint32_t seed) { return RandomPlayer<>(seed + offset); };
    auto greedy = [](std::uint32_t) { return GreedyPlayer<>{}; };
    using Factory = std::variant<decltype(random), decltype(greedy)>;
    return type == "random" ? Factory(random) : Factory(greedy);
}
}

int main(int argc, char** argv) {
    if (argc == 2 && std::string_view(argv[1]) == "--help") {
        std::cout << usage << '\n';
        return 0;
    }
    try {
        const auto opts = parse(argc, argv);
        const auto games = std::visit([&](auto a, auto b) {
            return run_parallel_tournament(a, b, opts.games, opts.seed, opts.threads, opts.budget);
        }, factory(opts.a, 0), factory(opts.b, 1));
        TournamentConfig config{opts.seed,
            {opts.a, opts.a == "random" ? std::optional(opts.seed) : std::nullopt},
            {opts.b, opts.b == "random" ? std::optional(opts.seed + 1u) : std::nullopt},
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
        std::cerr << e.what() << '\n' << usage << '\n';
        return 1;
    }
}
