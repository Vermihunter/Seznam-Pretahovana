#include <cli/common/command_output.hpp>
#include <cli/neural/nn-train/train.hpp>
#include <cli/runners.hpp>

#include <nlohmann/json.hpp>

#include <iostream>
#include <string_view>

namespace {
constexpr std::string_view usage = R"(nn-train --dataset DIR --output RUN_DIR [options]
nn-train --output RUN_DIR --resume [--epochs TOTAL] [--device auto|cpu|cuda]

  --dataset DIR            Persisted competition-board teacher dataset (repeatable)
  --warm-start FILE        Initialize from an inference model with a fresh optimizer
  --device auto|cpu|cuda   Default auto for new runs, saved device on resume
  --hidden-width N         Default 128, or the warm-start model's width
  --hidden-depth N         Default 3, or the warm-start model's depth
  --batch-size N           Default 64
  --epochs N               Total epochs, default 1 for a new run
  --learning-rate X        AdamW learning rate (default 0.001)
  --weight-decay X         AdamW weight decay (default 0.01)
  --seed N                 Initialization, split and training seed (default 42)
  --validation-percent N   Held-out opening groups (default 10)
  --test-percent N         Reserved test opening groups (default 10)

Each completed epoch publishes training.pt. The inference model is best.pt.
)";
} // namespace

// Run the nn-train command and report its exit status.
int pretahovana::apps::run_nn_train(int argc, char** argv) {
    using namespace pretahovana::cli;
    if (pretahovana::cli::help_requested(argc, argv)) {
        std::cout << usage;
        return 0;
    }
    try {
        std::cout << run_training(parse_train_options(argc, argv)).dump() << '\n';
    } catch (const std::exception& error) {
        return pretahovana::cli::report_error(error);
    }
    return 0;
}
