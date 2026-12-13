#include <cli/common/command_output.hpp>
#include <cli/offline/generate-dataset/options.hpp>
#include <cli/runners.hpp>
#include <neural/inference/device.hpp>
#include <neural/inference/torch_policy_value_predictor.hpp>

#include <nlohmann/json.hpp>

#include <iostream>

namespace {
constexpr std::string_view usage = R"(nn-self-play --model FILE --output DIR [options]
  --device auto|cpu|cuda   Inference device (default auto)
  --games N                Total games in the dataset (default 1)
  --threads N              Concurrent games (default 1)
  --seed N                 Base opening and move-sampling seed (default 42)
  --mcts-config FILE       Search settings and root-noise seed (default config/mcts.json)
  --simulations N          Override the per-move simulation cap
  --node-limit N           Maximum search nodes per move
  --move-time-ms N         Optional per-move deadline
  --temperature T          Sampling temperature (default 1, zero for greedy)
  --greedy-from-ply N      Switch to greedy at this many placements, including the opening
  --root-alpha A           Dirichlet concentration (default 0.3)
  --root-fraction F        Fraction of noise mixed into root priors (default 0.25)

Rerun the same settings to resume. Each complete game is checkpointed.
)";
}

// Run the nn-self-play command and report its exit status.
int pretahovana::apps::run_nn_self_play(int argc, char** argv) {
    using namespace pretahovana;
    if (pretahovana::cli::help_requested(argc, argv)) {
        std::cout << usage;
        return 0;
    }
    try {
        cli::SelfPlayArguments args;
        const auto options = cli::parse_dataset_options(argc, argv, &args);
        const auto& run = options.generation;
        const auto device = neural::select_device(args.device);
        auto checkpoint = neural::load_model_checkpoint(args.model);
        auto model = std::make_shared<neural::TorchPolicyValuePredictor<>>(
            std::move(checkpoint.network), device, checkpoint.model_id);
        training::SelfPlayGenerationOptions<> self_play{
            .games = run.games,
            .workers = run.workers,
            .seed = run.seed,
            .teacher = {std::get<training::MctsTeacherOptions>(run.teacher), args.noise, model,
                        checkpoint.payload_crc32},
            .move_time = run.move_time};
        const auto report = [&](const training::GenerationProgress& progress) {
            std::cerr << progress.resumed + progress.generated << '/' << run.games
                      << " games saved, " << progress.samples << " samples\n";
        };
        const auto result =
            training::generate_self_play_dataset(options.output, self_play, {}, report);
        const nlohmann::json summary = {{"output", options.output.string()},
                                        {"model", model->model_id()},
                                        {"games", run.games},
                                        {"generated", result.generated},
                                        {"resumed", result.resumed},
                                        {"samples", result.samples}};
        std::cout << summary.dump() << '\n';
    } catch (const std::exception& error) {
        return pretahovana::cli::report_error(error);
    }
    return 0;
}
