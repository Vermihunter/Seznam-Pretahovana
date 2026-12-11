#include "options.hpp"

#include "../alpha_beta_options.hpp"
#include <config/mcts_config.hpp>

#include <charconv>
#include <set>
#include <stdexcept>
#include <string_view>

namespace pretahovana::cli {
namespace {

template<class Integer>
Integer number(std::string_view flag, std::string_view text, Integer minimum) {
    Integer value{};
    const auto end = text.data() + text.size();
    const auto [pos, error] = std::from_chars(text.data(), end, value);
    if (error != std::errc{} || pos != end || value < minimum) {
        throw std::invalid_argument("Invalid number for " + std::string(flag));
    }
    return value;
}

} // namespace

DatasetOptions parse_dataset_options(int argc, char* argv[]) {
    DatasetOptions options;
    auto& run = options.generation;
    run.games = 1;
    run.seed = 42;

    std::string_view teacher = "mcts";
    AlphaBetaOptions search;
    std::optional<std::filesystem::path> mcts_config;
    std::optional<std::int64_t> simulations;
    std::set<std::string_view> seen;
    for (int i = 1; i < argc; ++i) {
        const std::string_view flag = argv[i];
        if (!seen.insert(flag).second) throw std::invalid_argument("Duplicate option " + std::string(flag));
        if (flag == "--sample-visits") continue;
        if (++i == argc || !*argv[i] || std::string_view(argv[i]).starts_with("--")) {
            throw std::invalid_argument("Missing value for " + std::string(flag));
        }
        const std::string_view value = argv[i];
        if (parse_alpha_beta_option(flag, value, search)) continue;
        if (flag == "--teacher") teacher = value;
        else if (flag == "--output") options.output = value;
        else if (flag == "--games") run.games = number<std::uint32_t>(flag, value, 1);
        else if (flag == "--threads") run.workers = number<std::uint32_t>(flag, value, 1);
        else if (flag == "--seed") run.seed = number<std::uint32_t>(flag, value, 0);
        else if (flag == "--move-time-ms") run.move_time = std::chrono::milliseconds(number<std::int64_t>(flag, value, 1));
        else if (flag == "--mcts-config") mcts_config = value;
        else if (flag == "--simulations") simulations = number<std::int64_t>(flag, value, 1);
        else throw std::invalid_argument("Unknown option " + std::string(flag));
    }

    if (options.output.empty()) throw std::invalid_argument("--output DIR is required");
    if (search.node_limit == 0) throw std::invalid_argument("--node-limit must be positive");
    if (teacher == "mcts") {
        if (seen.contains("--max-depth") || seen.contains("--endgame-empties")) {
            throw std::invalid_argument("--max-depth and --endgame-empties apply only to alpha-beta");
        }
        auto mcts = mcts_config ? load_mcts_options(*mcts_config) : load_mcts_options();
        if (simulations) mcts.simulation_limit = *simulations;
        run.teacher = training::MctsTeacherOptions{
            .search = mcts, .node_limit = search.node_limit, .sample_visits = seen.contains("--sample-visits")};
    } else if (teacher == "alphabeta" || teacher == "alpha-beta") {
        if (mcts_config || simulations || seen.contains("--sample-visits")) {
            throw std::invalid_argument("--mcts-config, --simulations and --sample-visits apply only to MCTS");
        }
        run.teacher = search;
    } else {
        throw std::invalid_argument("Unknown teacher " + std::string(teacher));
    }
    return options;
}

} // namespace pretahovana::cli
