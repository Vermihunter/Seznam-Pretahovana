#include <cli/common/alpha_beta_options.hpp>
#include <cli/common/cli_arguments.hpp>
#include <cli/offline/generate-dataset/options.hpp>
#include <config/mcts_config.hpp>

#include <set>
#include <stdexcept>
#include <string_view>

namespace pretahovana::cli {

namespace {

// Neural self-play adds model selection and root noise to the shared generation options.
bool parse_model_option(SelfPlayArguments& options, std::string_view flag, std::string_view value) {
    if (flag == "--model") {
        options.model = value;
    } else if (flag == "--device") {
        options.device = value;
    } else if (flag == "--root-alpha") {
        options.noise.alpha = option_number<double>(flag, value, 0);
    } else if (flag == "--root-fraction") {
        options.noise.fraction = option_number<double>(flag, value, 0);
    } else {
        return false;
    }

    return true;
}

} // namespace

// Resolve generation settings and select the teacher for this run.
DatasetOptions parse_dataset_options(int argc, char* argv[], SelfPlayArguments* self_play) {
    DatasetOptions options;
    auto& run = options.generation;

    std::string_view teacher = "mcts";
    AlphaBetaOptions search;
    std::optional<std::filesystem::path> mcts_config;
    std::optional<std::int64_t> simulations;
    training::TemperatureSchedule temperature;
    std::set<std::string_view> seen;

    for (int i = 1; i < argc; ++i) {
        const std::string_view flag = argv[i];
        if (!seen.insert(flag).second) {
            throw std::invalid_argument("Duplicate option " + std::string(flag));
        }
        if (flag == "--sample-visits") {
            continue;
        }

        const auto value = option_value(argc, argv, i, flag);
        if (parse_alpha_beta_option(flag, value, search)) {
            continue;
        }
        if (self_play && parse_model_option(*self_play, flag, value)) {
            continue;
        }

        if (!self_play && flag == "--teacher") {
            teacher = value;
        } else if (flag == "--output") {
            options.output = value;
        } else if (flag == "--games") {
            run.games = option_number<std::uint32_t>(flag, value, 1);
        } else if (flag == "--threads") {
            run.workers = option_number<std::uint32_t>(flag, value, 1);
        } else if (flag == "--seed") {
            run.seed = option_number<std::uint32_t>(flag, value, 0);
        } else if (flag == "--move-time-ms") {
            run.move_time = std::chrono::milliseconds(option_number<std::int64_t>(flag, value, 1));
        } else if (flag == "--mcts-config") {
            mcts_config = value;
        } else if (flag == "--temperature") {
            temperature.initial = option_number<double>(flag, value, 0);
            training::validate_temperature(temperature.initial);
        } else if (flag == "--greedy-from-ply") {
            temperature.greedy_from_ply = option_number<unsigned>(flag, value, 0);
        } else if (flag == "--simulations") {
            simulations = option_number<std::int64_t>(flag, value, 1);
        } else {
            throw std::invalid_argument("Unknown option " + std::string(flag));
        }
    }

    if (options.output.empty()) {
        throw std::invalid_argument("--output DIR is required");
    }
    if (search.node_limit == 0) {
        throw std::invalid_argument("--node-limit must be positive");
    }
    if (self_play) {
        if (self_play->model.empty()) {
            throw std::invalid_argument("--model FILE is required");
        }
        self_play->noise.validate();
    }

    // Explicit temperature settings select visit sampling even without the flag.
    const bool sample_visits = self_play || seen.contains("--sample-visits") ||
                               seen.contains("--temperature") ||
                               temperature.greedy_from_ply.has_value();
    if (teacher == "mcts") {
        if (seen.contains("--max-depth") || seen.contains("--endgame-empties")) {
            throw std::invalid_argument(
                "--max-depth and --endgame-empties apply only to alpha-beta");
        }
        auto mcts = mcts_config ? load_mcts_options(*mcts_config) : load_mcts_options();
        if (simulations) {
            mcts.simulation_limit = *simulations;
        }
        run.teacher = training::MctsTeacherOptions{.search = mcts,
                                                   .node_limit = search.node_limit,
                                                   .sample_visits = sample_visits,
                                                   .temperature = temperature};
    } else if (teacher == "alphabeta" || teacher == "alpha-beta") {
        if (mcts_config || simulations || sample_visits) {
            throw std::invalid_argument(
                "MCTS configuration, simulations and visit sampling apply only to MCTS");
        }
        run.teacher = search;
    } else {
        throw std::invalid_argument("Unknown teacher " + std::string(teacher));
    }
    return options;
}

} // namespace pretahovana::cli
