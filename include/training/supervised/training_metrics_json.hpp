#pragma once

#include <training/supervised/supervised_training.hpp>

#include <nlohmann/json.hpp>

namespace pretahovana::neural {
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(SplitMetrics, samples, batches, policy_loss, value_loss,
                                   total_loss, policy_accuracy, stone_mae)
} // namespace pretahovana::neural
