#include "training_step.hpp"
#include <neural/model/model_checkpoint.hpp>
#include <training/supervised/supervised_training.hpp>

#include <ATen/core/grad_mode.h>
#include <torch/optim/adamw.h>

#include <algorithm>
#include <cmath>
#include <limits>

namespace pretahovana::neural {
namespace {

// Stream one split through the network, enabling gradients only for training.
template <class Geometry>
SplitMetrics run_partition(PolicyValueNetworkImpl& model,
                           const training::DatasetSplit<Geometry>& data,
                           const SupervisedOptions& options, const BatchOptions& batches,
                           torch::optim::AdamW* optimizer) {
    const bool training = optimizer != nullptr;
    model.train(training);
    at::AutoGradMode grad_mode(training);
    const auto partition = training ? training::Partition::train : training::Partition::validation;
    const auto parameters = model.parameters();
    SplitMetrics sums;
    for_each_batch(data, partition, batches, [&](const TrainingBatch& cpu) {
        detail::run_batch(model, cpu, options, parameters, optimizer, sums);
    });
    if (!sums.samples) {
        throw std::invalid_argument("Training and validation each need samples");
    }
    return detail::mean_metrics(sums);
}

} // namespace

// Validate optimizer settings and place the model on the requested device.
torch::optim::AdamW make_supervised_optimizer(PolicyValueNetworkImpl& model,
                                              const SupervisedOptions& options) {
    if (!options.epochs || !options.batches.batch_size) {
        throw std::invalid_argument("Epochs and batch size must be positive");
    }
    if (!std::isfinite(options.learning_rate) || options.learning_rate <= 0 ||
        !std::isfinite(options.weight_decay) || options.weight_decay < 0) {
        throw std::invalid_argument(
            "AdamW needs a finite positive learning rate and finite nonnegative weight decay");
    }
    model.to(options.device);
    auto settings =
        torch::optim::AdamWOptions(options.learning_rate).weight_decay(options.weight_decay);
    return torch::optim::AdamW(model.parameters(), settings);
}

// Train with an epoch-specific batch order and evaluate the fixed validation split.
template <class Geometry>
EpochMetrics train_supervised_epoch(PolicyValueNetworkImpl& model,
                                    const training::DatasetSplit<Geometry>& data,
                                    const SupervisedOptions& options,
                                    torch::optim::AdamW& optimizer, std::size_t epoch_index) {
    if (model.options().holes != Geometry::board_size) {
        throw std::invalid_argument("Model and dataset board sizes differ");
    }
    for (auto partition : {training::Partition::train, training::Partition::validation}) {
        if (std::ranges::none_of(data.games(), [partition](const auto& game) {
                return game.partition == partition;
            })) {
            throw std::invalid_argument("Training and validation each need games");
        }
    }

    auto batches = options.batches;
    batches.seed += static_cast<std::uint32_t>(epoch_index);
    return {run_partition(model, data, options, batches, &optimizer),
            run_partition(model, data, options, options.batches, nullptr)};
}

// Save the checkpoint with the lowest validation loss observed so far.
template <class Geometry>
SupervisedReport
train_supervised(PolicyValueNetworkImpl& model, const training::DatasetSplit<Geometry>& data,
                 const SupervisedOptions& options, const std::filesystem::path& best_model,
                 const std::string& model_id) {
    if (model_id.empty() || best_model.empty()) {
        throw std::invalid_argument("Supply a checkpoint path and model ID");
    }
    auto optimizer = make_supervised_optimizer(model, options);
    SupervisedReport report;
    auto best_loss = std::numeric_limits<double>::infinity();
    for (std::size_t i = 0; i < options.epochs; ++i) {
        const auto& epoch =
            report.epochs.emplace_back(train_supervised_epoch(model, data, options, optimizer, i));
        if (epoch.validation.total_loss < best_loss) {
            best_loss = epoch.validation.total_loss;
            report.best_epoch = i + 1;
            save_model_checkpoint(best_model, model,
                                  model_id + "/epoch-" + std::to_string(report.best_epoch));
        }
    }
    return report;
}

template <class Geometry>
using Train = SupervisedReport(PolicyValueNetworkImpl&, const training::DatasetSplit<Geometry>&,
                               const SupervisedOptions&, const std::filesystem::path&,
                               const std::string&);
template Train<HexGeometry<1>> train_supervised<HexGeometry<1>>;
template Train<HexGeometry<2>> train_supervised<HexGeometry<2>>;
template Train<HexGeometry<3>> train_supervised<HexGeometry<3>>;
template Train<HexGeometry<4>> train_supervised<HexGeometry<4>>;

template <class Geometry>
using TrainEpoch = EpochMetrics(PolicyValueNetworkImpl&, const training::DatasetSplit<Geometry>&,
                                const SupervisedOptions&, torch::optim::AdamW&, std::size_t);
template TrainEpoch<HexGeometry<1>> train_supervised_epoch<HexGeometry<1>>;
template TrainEpoch<HexGeometry<2>> train_supervised_epoch<HexGeometry<2>>;
template TrainEpoch<HexGeometry<3>> train_supervised_epoch<HexGeometry<3>>;
template TrainEpoch<HexGeometry<4>> train_supervised_epoch<HexGeometry<4>>;

} // namespace pretahovana::neural
