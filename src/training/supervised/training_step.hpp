#pragma once

#include <training/supervised/supervised_training.hpp>

namespace pretahovana::neural::detail {

// Accumulate per-position metric sums. A supplied optimizer applies one update.
void run_batch(PolicyValueNetworkImpl& model, const TrainingBatch& cpu,
               const SupervisedOptions& options, std::span<const at::Tensor> parameters,
               torch::optim::AdamW* optimizer, SplitMetrics& sums);

// Normalize accumulated metrics by the number of sampled positions.
SplitMetrics mean_metrics(SplitMetrics sums);

} // namespace pretahovana::neural::detail
