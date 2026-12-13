#include "training_step.hpp"

#include <ATen/core/grad_mode.h>
#include <torch/optim/adamw.h>

#include <cmath>
#include <limits>

namespace pretahovana::neural {
namespace {

// Accumulate losses, policy agreement and stone-margin error for this batch.
void accumulate(SplitMetrics& sums, const PolicyValueOutput& output, const TrainingBatch& batch,
                const PolicyValueLoss& loss) {
    at::NoGradGuard guard;
    const auto legal_logits = output.policy_logits.masked_fill(
        batch.legal.logical_not(), -std::numeric_limits<float>::infinity());
    const auto move = legal_logits.argmax(1, /*keepdim=*/true);
    const auto teacher_max = batch.policy.amax({1}, /*keepdim=*/true);
    const auto correct = batch.policy.gather(1, move).eq(teacher_max).sum();
    const auto stone_error = output.value.sub(batch.value).abs().sum().mul(batch.policy.size(1));

    // Collect the scalar metrics in one device-to-host transfer per batch.
    const auto metrics =
        at::stack({loss.policy, loss.value, loss.total, correct, stone_error}).cpu();
    const auto values = metrics.accessor<float, 1>();
    if (!std::isfinite(values[2])) {
        throw std::runtime_error("Nonfinite supervised loss");
    }

    // Weight losses by sample count so a short final batch has proportional influence.
    const auto count = batch.features.size(0);
    sums.policy_loss += static_cast<double>(values[0]) * count;
    sums.value_loss += static_cast<double>(values[1]) * count;
    sums.total_loss += static_cast<double>(values[2]) * count;
    sums.policy_accuracy += values[3];
    sums.stone_mae += values[4];
    sums.samples += count;
    ++sums.batches;
}

} // namespace

// Evaluate one batch and update parameters only when an optimizer is present.
void detail::run_batch(PolicyValueNetworkImpl& model, const TrainingBatch& cpu,
                       const SupervisedOptions& options, std::span<const at::Tensor> parameters,
                       torch::optim::AdamW* optimizer, SplitMetrics& sums) {
    const TrainingBatch batch{.features = cpu.features.to(options.device),
                              .legal = cpu.legal.to(options.device),
                              .policy = cpu.policy.to(options.device),
                              .value = cpu.value.to(options.device)};
    const auto output = model.forward(batch.features);
    const auto loss = policy_value_loss(output, batch, options.loss, parameters);
    accumulate(sums, output, batch, loss);

    // Validation batches collect the same metrics without taking a gradient step.
    if (optimizer) {
        optimizer->zero_grad();
        loss.total.backward();
        optimizer->step();
    }
}

// Convert accumulated totals to per-sample means for a nonempty split.
SplitMetrics detail::mean_metrics(SplitMetrics sums) {
    sums.policy_loss /= sums.samples;
    sums.value_loss /= sums.samples;
    sums.total_loss /= sums.samples;
    sums.policy_accuracy /= sums.samples;
    sums.stone_mae /= sums.samples;
    return sums;
}

} // namespace pretahovana::neural
