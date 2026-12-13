#include <neural/inference/legal_move_mask.hpp>
#include <training/supervised/policy_value_loss.hpp>
#include <training/supervised/training_batch.hpp>

#include <cmath>

namespace pretahovana::neural {
namespace {

void check_batch(const PolicyValueOutput& output, const TrainingBatch& batch) {
    const auto& logits = output.policy_logits;
    TORCH_CHECK(logits.defined() && logits.dim() == 2 && logits.numel() > 0 &&
                    logits.is_floating_point(),
                "Expected nonempty floating-point policy logits [B, H]");
    TORCH_CHECK(batch.policy.defined() && batch.policy.sizes() == logits.sizes(),
                "Expected policy targets [B, H]");
    TORCH_CHECK(batch.legal.defined() && batch.legal.sizes() == logits.sizes() &&
                    batch.legal.scalar_type() == at::kBool,
                "Expected boolean legal mask [B, H]");
    TORCH_CHECK(output.value.defined() && output.value.dim() == 2 &&
                    output.value.size(0) == logits.size(0) && output.value.size(1) == 1,
                "Expected value predictions [B, 1]");
    TORCH_CHECK(batch.value.defined() && batch.value.sizes() == output.value.sizes(),
                "Expected value targets [B, 1]");
    TORCH_CHECK(batch.policy.is_floating_point() && batch.value.is_floating_point() &&
                    output.value.is_floating_point(),
                "Policy targets, value targets and value predictions must be floating point");
    TORCH_CHECK(
        batch.policy.device() == logits.device() && batch.legal.device() == logits.device() &&
            batch.value.device() == logits.device() && output.value.device() == logits.device(),
        "Predictions and targets must share a device");

    // One device-to-host check for the batch. The unit-mass requirement also excludes terminal boards.
    const auto in_range = batch.policy.ge(0).logical_and(batch.policy.le(1));
    const auto on_legal_holes = batch.legal.logical_or(batch.policy.eq(0));
    const auto unit_mass =
        batch.policy.sum(-1, /*keepdim=*/false, at::kDouble).sub(1).abs().le(1e-6);
    const auto valid_policy =
        in_range.logical_and(on_legal_holes).all().logical_and(unit_mass.all());
    const auto valid_value = batch.value.abs().le(1).all();
    TORCH_CHECK(valid_policy.logical_and(valid_value).item<bool>(),
                "Expected unit policy mass on legal moves and finite score targets in [-1, 1]");
}

at::Tensor squared_parameter_sum(const at::Tensor& reference,
                                 std::span<const at::Tensor> parameters) {
    TORCH_CHECK(!parameters.empty(), "L2 regularization needs model parameters");
    auto sum = reference.new_zeros({});
    for (const auto& parameter : parameters) {
        TORCH_CHECK(parameter.defined() && parameter.is_floating_point() &&
                        parameter.device() == reference.device(),
                    "L2 parameters must be floating point and on the prediction device");
        sum = sum.add(parameter.square().sum());
    }
    return sum;
}

} // namespace

PolicyValueLoss policy_value_loss(const PolicyValueOutput& output, const TrainingBatch& batch,
                                  LossWeights weights, std::span<const at::Tensor> parameters) {
    for (const double weight : {weights.policy, weights.value, weights.l2}) {
        TORCH_CHECK(std::isfinite(weight) && weight >= 0,
                    "Loss weights must be finite and nonnegative");
    }
    check_batch(output, batch);

    const auto log_probs = masked_log_softmax(output.policy_logits, batch.legal);
    // Zero-mass moves contribute nothing. Replace their log probabilities before multiplying.
    const auto supported = log_probs.masked_fill(batch.policy.eq(0), 0);
    const auto policy = batch.policy.mul(supported).sum(-1).neg().mean();
    const auto value = output.value.sub(batch.value).square().mean();
    const auto l2 =
        weights.l2 > 0 ? squared_parameter_sum(policy, parameters) : policy.new_zeros({});
    const auto total = policy.mul(weights.policy).add(value, weights.value).add(l2, weights.l2);
    return {policy, value, l2, total};
}

} // namespace pretahovana::neural
