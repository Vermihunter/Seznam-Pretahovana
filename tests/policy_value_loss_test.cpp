#include <neural/inference/device.hpp>
#include <training/supervised/policy_value_loss.hpp>
#include <training/supervised/training_batch.hpp>

#include <ATen/ops/tensor.h>
#include <gtest/gtest.h>

#include <cmath>
#include <limits>

namespace pretahovana::neural {
namespace {

TEST(Neural, PolicyValueLossMatchesSoftTargetsAndWeightedGradients) {
    const auto device = select_device("auto");
    const auto logits = at::tensor({std::log(3.f), 0.f, 900.f, 7.f, 8.f, 9.f})
                            .reshape({2, 3})
                            .to(device)
                            .set_requires_grad(true);
    const auto prediction =
        at::tensor({0.25f, -0.25f}).reshape({2, 1}).to(device).set_requires_grad(true);
    TrainingBatch batch;
    batch.policy = at::tensor({0.25f, 0.75f, 0.f, 0.f, 0.f, 1.f}).reshape({2, 3}).to(device);
    batch.legal = batch.policy.gt(0);
    batch.value = at::tensor({1.f, 0.25f}).reshape({2, 1}).to(device);
    const auto parameter = at::tensor({3.f, -4.f}).to(device).set_requires_grad(true);
    const std::array parameters{parameter};
    const auto loss = policy_value_loss({logits, prediction}, batch,
                                        {.policy = 2, .value = .5, .l2 = .125}, parameters);

    const double entropy = -(0.25 * std::log(0.75) + 0.75 * std::log(0.25)) / 2;
    EXPECT_NEAR(loss.policy.item<double>(), entropy, 1e-6);
    EXPECT_DOUBLE_EQ(loss.value.item<double>(), 0.40625);
    EXPECT_DOUBLE_EQ(loss.l2.item<double>(), 25);
    EXPECT_NEAR(loss.total.item<double>(), 2 * entropy + 0.5 * 0.40625 + 0.125 * 25, 1e-6);
    loss.total.backward();
    EXPECT_TRUE(logits.grad().allclose(
        at::tensor({.5f, -.5f, 0.f, 0.f, 0.f, 0.f}).reshape({2, 3}).to(device)));
    EXPECT_TRUE(prediction.grad().allclose(at::tensor({-.375f, -.25f}).reshape({2, 1}).to(device)));
    EXPECT_TRUE(parameter.grad().allclose(at::tensor({.75f, -1.f}).to(device)));
}

TEST(Neural, PolicyValueLossStaysFiniteWithExtremeLogitsAndZeroMoveTargets) {
    const auto device = select_device("auto");
    const auto logits =
        at::tensor({1e20f, 10000.f, -10000.f}).reshape({1, 3}).to(device).set_requires_grad(true);
    TrainingBatch batch;
    batch.policy = at::tensor({0.f, 0.f, 1.f}).reshape({1, 3}).to(device);
    batch.legal = logits.lt(1e20);
    batch.value = at::tensor({0.f}).reshape({1, 1}).to(device);
    const auto loss = policy_value_loss({logits, batch.value}, batch);
    EXPECT_FLOAT_EQ(loss.total.item<float>(), 20000.f);
    EXPECT_FLOAT_EQ(loss.l2.item<float>(), 0.f);
    loss.total.backward();
    EXPECT_TRUE(logits.grad().allclose(at::tensor({0.f, 1.f, -1.f}).reshape({1, 3}).to(device)));
}

TEST(Neural, PolicyValueLossRejectsMalformedBatchesAndWeights) {
    TrainingBatch batch;
    batch.policy = at::tensor({1.f, 0.f}).reshape({1, 2});
    batch.legal = batch.policy.gt(0);
    batch.value = at::tensor({0.f}).reshape({1, 1});
    const PolicyValueOutput output{batch.policy.clone(), batch.value.clone()};
    EXPECT_THROW(policy_value_loss({output.policy_logits, output.value.squeeze(1)}, batch),
                 c10::Error);
    EXPECT_THROW(policy_value_loss(output, batch, {.policy = -1}), c10::Error);
    EXPECT_THROW(policy_value_loss(output, batch, {.l2 = 1}), c10::Error);
    EXPECT_THROW(
        policy_value_loss(output, batch, {.value = std::numeric_limits<double>::infinity()}),
        c10::Error);

    auto invalid = batch;
    invalid.legal = batch.policy;
    EXPECT_THROW(policy_value_loss(output, invalid), c10::Error);
    invalid = batch;
    invalid.legal = batch.legal.logical_not();
    EXPECT_THROW(policy_value_loss(output, invalid), c10::Error);
    invalid.legal = batch.policy.lt(0);
    invalid.policy = batch.policy.mul(0);
    EXPECT_THROW(policy_value_loss(output, invalid), c10::Error);
    for (const float mass : {0.5f, -1.f, 1.1f, std::numeric_limits<float>::quiet_NaN()}) {
        invalid = batch;
        invalid.policy = at::tensor({mass, 0.f}).reshape({1, 2});
        EXPECT_THROW(policy_value_loss(output, invalid), c10::Error);
    }
    for (const float score : {-1.01f, 1.01f, std::numeric_limits<float>::quiet_NaN()}) {
        invalid = batch;
        invalid.value = at::tensor({score}).reshape({1, 1});
        EXPECT_THROW(policy_value_loss(output, invalid), c10::Error);
    }
}
} // namespace
} // namespace pretahovana::neural
