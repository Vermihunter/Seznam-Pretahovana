#include <cli/neural/nn-train/checkpoint.hpp>
#include <cli/neural/nn-train/train.hpp>
#include <neural/inference/device.hpp>
#include <neural/model/model_checkpoint.hpp>
#include <training/run_lock.hpp>

#include <ATen/Context.h>
#include <ATen/core/grad_mode.h>

#include <iostream>

namespace pretahovana::cli {
namespace {
namespace fs = std::filesystem;
using namespace neural;
using Split = training::DatasetSplit<CompetitionGeometry>;

using Network = std::unique_ptr<PolicyValueNetworkImpl>;
Network initialize_model(const TrainOptions& options, TrainConfig& config) {
    at::manual_seed(config.seed);
    if (!options.warm_start) {
        return std::make_unique<PolicyValueNetworkImpl>(PolicyValueOptions{
            .hidden_width = config.hidden_width, .hidden_depth = config.hidden_depth});
    }
    auto loaded = load_model_checkpoint(*options.warm_start);
    const auto architecture = loaded.network->options();
    if ((options.width_given && architecture.hidden_width != config.hidden_width) ||
        (options.depth_given && architecture.hidden_depth != config.hidden_depth)) {
        throw std::invalid_argument("Warm-start model differs from the requested architecture");
    }
    config.hidden_width = architecture.hidden_width;
    config.hidden_depth = architecture.hidden_depth;
    return std::move(loaded.network);
}

void copy_weights(const PolicyValueNetworkImpl& model, PolicyValueNetworkImpl& best) {
    at::NoGradGuard guard;
    const auto source = model.named_parameters();
    for (const auto& target : best.named_parameters())
        target.value().copy_(source[target.key()]);
}

} // namespace

nlohmann::json run_training(const TrainOptions& options) {
    std::optional<c10::Device> requested_device;
    if (options.device)
        requested_device = select_device(*options.device);
    const auto checkpoint = options.output / "training.pt";
    if (options.resume && !fs::exists(checkpoint))
        throw std::invalid_argument("No training.pt in the run directory");
    fs::create_directories(options.output);
    training::RunLock lock(options.output);
    if (!options.resume && !fs::is_empty(options.output))
        throw std::invalid_argument("New run needs an empty output directory");

    TrainState state;
    std::optional<SavedTraining> saved;
    if (options.resume) {
        saved = open_training(checkpoint, requested_device);
        state = std::move(saved->state);
    } else {
        state.config = options.config;
        state.model_id = fs::canonical(options.output).filename().string();
    }
    const auto device =
        requested_device ? *requested_device : select_device(saved ? state.device : "auto");
    state.device = device.str();
    if (options.epochs)
        state.target_epochs = *options.epochs;
    if (state.target_epochs < state.history.size())
        throw std::invalid_argument("--epochs precedes the saved epoch");

    const auto& config = state.config;
    const auto data = saved ? Split::from_manifest(state.split)
                            : Split(options.datasets, {config.seed, options.validation_percent,
                                                       options.test_percent});
    if (!saved)
        state.split = data.manifest();
    auto model = initialize_model(options, state.config);
    const SupervisedOptions fit{.epochs = state.target_epochs,
                                .learning_rate = config.learning_rate,
                                .weight_decay = config.weight_decay,
                                .device = device,
                                .batches = {.batch_size = config.batch_size, .seed = config.seed}};
    auto optimizer = make_supervised_optimizer(*model, fit);
    PolicyValueNetworkImpl best(model->options());
    best.to(device);
    const auto publish_best = [&] {
        save_model_checkpoint(options.output / "best.pt", best,
                              state.model_id + "/epoch-" + std::to_string(state.best_epoch));
    };
    if (saved) {
        restore_training(*saved, *model, optimizer, best);
        saved.reset();
        publish_best(); // Recover the export if the process stopped immediately after publishing training.pt.
    }

    while (state.history.size() < state.target_epochs) {
        const auto result =
            train_supervised_epoch(*model, data, fit, optimizer, state.history.size());
        const auto epoch = state.history.size() + 1;
        const bool improved =
            !state.best_epoch || result.validation.total_loss <
                                     state.history.at(state.best_epoch - 1).validation.total_loss;
        state.history.push_back(result);
        state.step += result.training.batches;
        if (improved) {
            state.best_epoch = epoch;
            copy_weights(*model, best);
        }
        save_training(checkpoint, state, *model, optimizer, best);
        if (improved)
            publish_best();
        std::cerr << "Saved epoch " << epoch << '/' << state.target_epochs << ", validation loss "
                  << result.validation.total_loss << '\n';
    }
    return training_summary(state);
}
} // namespace pretahovana::cli
