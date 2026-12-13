#include <cli/common/cli_arguments.hpp>
#include <cli/common/command_output.hpp>
#include <cli/neural/nn-reinforce/experiment.hpp>
#include <cli/runners.hpp>

#include <nlohmann/json.hpp>

#include <charconv>
#include <iostream>
#include <set>

namespace {
using pretahovana::cli::ExperimentArguments;

constexpr std::string_view usage =
    R"(nn-reinforce --output DIR (--initial FILE | --random) [options]
nn-reinforce --output DIR --resume [--iterations TOTAL]

  --config FILE          JSON overrides for config/reinforcement.json
  --replay DIR           Experiment's replay directory (default OUTPUT/replay)
  --iterations TOTAL     Total iterations to complete (default 1, may increase on resume)
  --dataset DIR          Mix a teacher dataset into replay (repeatable)
  --exclude-dataset DIR  Exclude upstream training openings from evaluation (repeatable)

Settings, checkpoints, games and evaluation reports are saved locally.
)";

ExperimentArguments parse(int argc, char** argv) {
    ExperimentArguments args;
    std::set<std::string_view> seen;
    for (int i = 1; i < argc; ++i) {
        const std::string_view flag = argv[i];
        if (!seen.insert(flag).second && flag != "--dataset" && flag != "--exclude-dataset")
            throw std::invalid_argument("Duplicate " + std::string(flag));
        if (flag == "--random") {
            args.random = true;
            continue;
        }
        if (flag == "--resume") {
            args.resume = true;
            continue;
        }
        const auto value = pretahovana::cli::option_value(argc, argv, i, flag);
        if (flag == "--output")
            args.output = value;
        else if (flag == "--config")
            args.config = value;
        else if (flag == "--initial")
            args.initial = value;
        else if (flag == "--replay")
            args.replay = value;
        else if (flag == "--dataset")
            args.datasets.emplace_back(value);
        else if (flag == "--exclude-dataset")
            args.exclude_datasets.emplace_back(value);
        else if (flag == "--iterations") {
            unsigned total{};
            const auto end = value.data() + value.size();
            const auto [pos, error] = std::from_chars(value.data(), end, total);
            if (error != std::errc{} || pos != end || !total)
                throw std::invalid_argument("Invalid iteration count");
            args.iterations = total;
        } else
            throw std::invalid_argument("Unknown option " + std::string(flag));
    }
    if (args.output.empty())
        throw std::invalid_argument("--output DIR is required");
    if (args.resume) {
        for (auto flag : seen)
            if (flag != "--resume" && flag != "--output" && flag != "--iterations")
                throw std::invalid_argument("Resume restores " + std::string(flag) +
                                            " from experiment.json");
    } else if (args.random == !args.initial.empty()) {
        throw std::invalid_argument("Choose one of --initial FILE and --random");
    }
    return args;
}
} // namespace

// Run the nn-reinforce command and report its exit status.
int pretahovana::apps::run_nn_reinforce(int argc, char** argv) {
    if (pretahovana::cli::help_requested(argc, argv)) {
        std::cout << usage;
        return 0;
    }
    try {
        std::cout << pretahovana::cli::run_experiment(parse(argc, argv)).dump() << '\n';
    } catch (const std::exception& error) {
        return pretahovana::cli::report_error(error);
    }
    return 0;
}
