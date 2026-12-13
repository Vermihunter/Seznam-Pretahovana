#include <cli/common/cli_arguments.hpp>
#include <cli/neural/nn-train/options.hpp>

#include <CLI/CLI.hpp>

#include <cmath>
#include <set>

namespace pretahovana::cli {
namespace {

// Keep the decimal grammar and finite lower bounds used by training checkpoints.
template <class Number, class Destination>
void add_number(CLI::App& app, const std::string& flag, Destination& destination, Number minimum) {
    auto assign = [flag, minimum, &destination](const std::string& text) {
        const auto value = option_number(flag, text, minimum);
        if (!std::isfinite(value)) {
            throw std::invalid_argument("Invalid number for " + flag);
        }

        destination = value;
    };

    // Validate numbers in argument order so the first invalid value is reported.
    app.add_option_function<std::string>(flag, assign)->trigger_on_parse();
}

// Bind training paths and runtime controls directly to the application settings.
void add_inputs(CLI::App& app, TrainOptions& options) {
    app.add_option_function<std::string>(
           "--dataset",
           [&options](const std::string& path) { options.datasets.emplace_back(path); })
        ->trigger_on_parse();

    app.add_option("--output", options.output);
    app.add_option("--warm-start", options.warm_start);
    app.add_option("--device", options.device);
    app.add_flag("--resume", options.resume);
}

// Register model, optimizer and split settings with their inclusive minimums.
void add_training_options(CLI::App& app, TrainOptions& options) {
    auto& config = options.config;
    add_number(app, "--hidden-width", config.hidden_width, 1);
    add_number(app, "--hidden-depth", config.hidden_depth, 1);

    // Checkpointed optimizer settings and the requested length of the run.
    add_number(app, "--epochs", options.epochs, 1u);
    add_number(app, "--batch-size", config.batch_size, 1u);
    add_number(app, "--learning-rate", config.learning_rate, 0.0);
    add_number(app, "--weight-decay", config.weight_decay, 0.0);

    // Reproducible dataset partitioning and training order.
    add_number(app, "--seed", config.seed, 0u);
    add_number(app, "--validation-percent", options.validation_percent, 1u);
    add_number(app, "--test-percent", options.test_percent, 0u);
}

// Enforce the existing separate-token syntax before CLI11 binds the values.
std::set<std::string_view> parse_arguments(CLI::App& app, int argc, char** argv) {
    std::set<std::string_view> seen;
    int option_index = 1;
    try {
        for (int i = 1; i < argc; ++i) {
            option_index = i;
            const std::string_view flag = argv[i];
            if (!seen.insert(flag).second && flag != "--dataset") {
                throw std::invalid_argument("Duplicate " + std::string(flag));
            }

            // Resume is the only switch. Every other token needs a separate value.
            if (flag == "--resume") {
                continue;
            }

            option_value(argc, argv, i, flag);
            if (!app.get_option_no_throw(std::string(flag))) {
                throw std::invalid_argument("Unknown option " + std::string(flag));
            }
        }
    } catch (const std::invalid_argument&) {
        // An invalid number earlier on the command line takes precedence.
        app.parse(option_index, argv);
        throw;
    }

    app.parse(argc, argv);
    return seen;
}

// Resume accepts only runtime controls because the checkpoint owns the training settings.
void validate_inputs(const TrainOptions& options, const std::set<std::string_view>& seen) {
    if (options.output.empty()) {
        throw std::invalid_argument("--output DIR is required");
    }

    if (!options.resume) {
        if (options.datasets.empty()) {
            throw std::invalid_argument("Supply at least one --dataset DIR");
        }
        return;
    }

    for (const auto flag : seen) {
        if (flag != "--resume" && flag != "--output" && flag != "--epochs" && flag != "--device") {
            throw std::invalid_argument("Resume restores " + std::string(flag) +
                                        " from the checkpoint");
        }
    }
}

} // namespace

// Bind the command line and record explicit architecture overrides for warm starts.
TrainOptions parse_train_options(int argc, char* argv[]) {
    TrainOptions options;
    CLI::App app;
    app.set_help_flag(); // The runner handles the standalone --help invocation.
    add_inputs(app, options);
    add_training_options(app, options);

    const auto seen = parse_arguments(app, argc, argv);
    options.width_given = seen.contains("--hidden-width");
    options.depth_given = seen.contains("--hidden-depth");
    validate_inputs(options, seen);
    return options;
}

} // namespace pretahovana::cli
