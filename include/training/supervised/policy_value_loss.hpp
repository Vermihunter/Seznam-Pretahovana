#pragma once

#include <neural/model/policy_value_output.hpp>

#include <span>

namespace pretahovana::neural {

struct TrainingBatch;

struct LossWeights {
    double policy = 1.0;
    double value = 1.0;
    double l2 = 0.0;
};

struct PolicyValueLoss {
    at::Tensor policy; // Mean cross-entropy over boards.
    at::Tensor value;  // Mean squared error on normalized stone margins.
    at::Tensor l2;     // Sum of squared supplied parameters, or zero when disabled.
    at::Tensor total;  // Weighted sum for backward().
};

// Compare batched network output with finalized targets on the same device.
// Pass the parameters to penalize when enabling L2. Each component is an unweighted scalar.
PolicyValueLoss policy_value_loss(const PolicyValueOutput& output, const TrainingBatch& batch,
                                  LossWeights weights = {},
                                  std::span<const at::Tensor> parameters = {});

} // namespace pretahovana::neural
