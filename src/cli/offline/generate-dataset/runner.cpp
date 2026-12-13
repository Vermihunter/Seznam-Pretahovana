#include <cli/common/command_output.hpp>
#include <cli/offline/generate-dataset/options.hpp>
#include <cli/runners.hpp>

#include <nlohmann/json.hpp>

#include <iostream>
#include <string_view>

namespace {
constexpr std::string_view usage = R"(generate-dataset --output DIR [options]
  --teacher mcts|alphabeta   Both sides use this teacher (default mcts)
  --games N                 Total games in the dataset (default 1)
  --threads N               Maximum concurrent games (default 1)
  --seed N                  Base opening seed (default 42)
  --node-limit N            Maximum search nodes per move
  --move-time-ms N          Optional time budget per move
MCTS options
  --mcts-config FILE        Search settings (default config/mcts.json)
  --simulations N           Override the per-move simulation cap
  --sample-visits           Draw moves from root visits at temperature 1
  --temperature T           Enable sampling at T >= 0 (0 selects the most visited move)
  --greedy-from-ply N       Sample before N placements, then choose the most visited move
Alpha-beta options
  --max-depth N             Search depth in plies
  --endgame-empties N       Extend search to the end at this threshold

Rerun with the same output and search settings to resume. The thread count may change.
)";
}

// Run the generate-dataset command and report its exit status.
int pretahovana::apps::run_generate_dataset(int argc, char** argv) {
    if (pretahovana::cli::help_requested(argc, argv)) {
        std::cout << usage;
        return 0;
    }
    try {
        const auto options = pretahovana::cli::parse_dataset_options(argc, argv);
        const auto games = options.generation.games;
        const auto report = [games](const pretahovana::training::GenerationProgress& progress) {
            std::cerr << progress.resumed + progress.generated << '/' << games << " games saved, "
                      << progress.samples << " samples\n";
        };
        const auto result = pretahovana::training::generate_teacher_dataset(
            options.output, options.generation, {}, report);
        const nlohmann::json summary = {{"output", options.output.string()},
                                        {"games", games},
                                        {"generated", result.generated},
                                        {"resumed", result.resumed},
                                        {"samples", result.samples}};
        std::cout << summary.dump() << '\n';
    } catch (const std::exception& error) {
        return pretahovana::cli::report_error(error);
    }
    return 0;
}
