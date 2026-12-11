#include <neural/supervised_training.hpp>
#include <neural/model_checkpoint.hpp>

#include <ATen/core/grad_mode.h>
#include <torch/optim/adamw.h>

#include <algorithm>
#include <cmath>
#include <limits>

namespace pretahovana::neural {
namespace {

void accumulate(SplitMetrics& sums, const PolicyValueOutput& output, const TrainingBatch& batch,
                const PolicyValueLoss& loss) {
    at::NoGradGuard guard;
    const auto legal_logits = output.policy_logits.masked_fill(batch.legal.logical_not(),
                                                               -std::numeric_limits<float>::infinity());
    const auto move = legal_logits.argmax(1, /*keepdim=*/true);
    const auto teacher_max = batch.policy.amax({1}, /*keepdim=*/true);
    const auto correct = batch.policy.gather(1, move).eq(teacher_max).sum();
    const auto stone_error = output.value.sub(batch.value).abs().sum().mul(batch.policy.size(1));

    // Collect the scalar metrics in one device-to-host transfer per batch.
    const auto metrics = at::stack({loss.policy, loss.value, loss.total, correct, stone_error}).cpu();
    const auto values = metrics.accessor<float, 1>();
    if (!std::isfinite(values[2])) throw std::runtime_error("Nonfinite supervised loss");
    const auto count = batch.features.size(0);
    sums.policy_loss += static_cast<double>(values[0]) * count;
    sums.value_loss += static_cast<double>(values[1]) * count;
    sums.total_loss += static_cast<double>(values[2]) * count;
    sums.policy_accuracy += values[3];
    sums.stone_mae += values[4];
    sums.samples += count;
    ++sums.batches;
}

template<class Geometry>
SplitMetrics run_partition(PolicyValueNetworkImpl& model, const training::DatasetSplit<Geometry>& data,
                           const SupervisedOptions& options, BatchOptions batches, torch::optim::AdamW* optimizer) {
    const bool training = optimizer != nullptr;
    model.train(training);
    at::AutoGradMode grad_mode(training);
    const auto partition = training ? training::Partition::train : training::Partition::validation;
    const auto parameters = model.parameters();
    SplitMetrics sums;
    for_each_batch(data, partition, batches, [&](const TrainingBatch& cpu) {
        const TrainingBatch batch{.features = cpu.features.to(options.device), .legal = cpu.legal.to(options.device),
                                  .policy = cpu.policy.to(options.device), .value = cpu.value.to(options.device)};
        const auto output = model.forward(batch.features);
        const auto loss = policy_value_loss(output, batch, options.loss, parameters);
        accumulate(sums, output, batch, loss);
        if (optimizer) {
            optimizer->zero_grad();
            loss.total.backward();
            optimizer->step();
        }
    });
    if (!sums.samples) throw std::invalid_argument("Training and validation each need samples");
    sums.policy_loss /= sums.samples;
    sums.value_loss /= sums.samples;
    sums.total_loss /= sums.samples;
    sums.policy_accuracy /= sums.samples;
    sums.stone_mae /= sums.samples;
    return sums;
}

} // namespace

template<class Geometry>
SupervisedReport train_supervised(PolicyValueNetworkImpl& model, const training::DatasetSplit<Geometry>& data,
                                  const SupervisedOptions& options, const std::filesystem::path& best_model,
                                  const std::string& model_id) {
    if (!options.epochs || !options.batches.batch_size) throw std::invalid_argument("Epochs and batch size must be positive");
    if (!std::isfinite(options.learning_rate) || options.learning_rate <= 0 ||
        !std::isfinite(options.weight_decay) || options.weight_decay < 0) {
        throw std::invalid_argument("AdamW needs a finite positive learning rate and finite nonnegative weight decay");
    }
    if (model_id.empty() || best_model.empty()) throw std::invalid_argument("Supply a checkpoint path and model ID");
    if (model.options().holes != Geometry::board_size) throw std::invalid_argument("Model and dataset board sizes differ");
    for (auto partition : {training::Partition::train, training::Partition::validation}) {
        if (std::ranges::none_of(data.games(), [partition](const auto& game) { return game.partition == partition; })) {
            throw std::invalid_argument("Training and validation each need games");
        }
    }

    model.to(options.device);
    torch::optim::AdamW optimizer(model.parameters(), torch::optim::AdamWOptions(options.learning_rate)
                                                          .weight_decay(options.weight_decay));
    SupervisedReport report;
    auto best_loss = std::numeric_limits<double>::infinity();
    auto training_batches = options.batches;
    for (std::size_t i = 0; i < options.epochs; ++i) {
        auto& epoch = report.epochs.emplace_back();
        epoch.training = run_partition(model, data, options, training_batches, &optimizer);
        epoch.validation = run_partition(model, data, options, options.batches, nullptr);
        if (epoch.validation.total_loss < best_loss) {
            best_loss = epoch.validation.total_loss;
            report.best_epoch = i + 1;
            save_model_checkpoint(best_model, model, model_id + "/epoch-" + std::to_string(report.best_epoch));
        }
        ++training_batches.seed;
    }
    return report;
}

template<class Geometry>
using Train = SupervisedReport(PolicyValueNetworkImpl&, const training::DatasetSplit<Geometry>&,
                               const SupervisedOptions&, const std::filesystem::path&, const std::string&);
template Train<HexGeometry<1>> train_supervised<HexGeometry<1>>;
template Train<HexGeometry<2>> train_supervised<HexGeometry<2>>;
template Train<HexGeometry<3>> train_supervised<HexGeometry<3>>;
template Train<HexGeometry<4>> train_supervised<HexGeometry<4>>;

} // namespace pretahovana::neural
