#include <neural/inference/board_encoding.hpp>
#include <neural/inference/device.hpp>
#include <neural/model/policy_value_network.hpp>

#include <ATen/Context.h>
#include <ATen/core/grad_mode.h>
#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <cstdint>
#include <stdexcept>

namespace pretahovana::neural {
namespace {

TEST(Neural, DefaultNetworkPredictsPolicyAndValueForEachCompetitionBoard) {
    using Position = MctsPosition<CompetitionGeometry>;
    const std::array positions{
        Position{Board<>{}, Side::first},
        Position{Board<>::from_stones(1, 2).value(), Side::second}
    };
    const auto features = encode_boards<CompetitionGeometry>(positions);
    at::manual_seed(42);
    PolicyValueNetwork network;
    const auto [logits, value] = network->forward(features);
    ASSERT_EQ(logits.sizes(), (at::IntArrayRef{2, 37}));
    ASSERT_EQ(value.sizes(), (at::IntArrayRef{2, 1}));
    EXPECT_TRUE(logits.isfinite().all().item<bool>());
    EXPECT_TRUE(value.abs().le(1).all().item<bool>());

    const auto single = network->forward(features[1]);
    EXPECT_TRUE(single.policy_logits.allclose(logits[1], 1e-5, 1e-6));
    EXPECT_TRUE(single.value.allclose(value[1], 1e-5, 1e-6));
}

TEST(Neural, CustomNetworkMovesAndTrainsAllLayersOnSelectedDevice) {
    using Geometry = HexGeometry<1>;
    const auto device = select_device("auto");
    at::manual_seed(42);
    PolicyValueNetwork network(PolicyValueOptions{.holes = Geometry::board_size, .hidden_width = 5, .hidden_depth = 2});
    network->to(device);
    const auto features = encode_board(MctsPosition{Board<Geometry>{}, Side::first}).to(device);
    const auto [logits, value] = network->forward(features);
    ASSERT_EQ(logits.sizes(), (at::IntArrayRef{7}));
    ASSERT_EQ(value.sizes(), (at::IntArrayRef{1}));
    EXPECT_EQ(logits.device(), features.device());
    EXPECT_EQ(value.device(), features.device());

    logits.sum().add(value.sum()).backward();
    const auto parameters = network->parameters();
    EXPECT_EQ(parameters.size(), 8u); // Weights and biases for two hidden layers and both heads.
    std::int64_t count = 0;
    for (const auto& parameter : parameters) {
        count += parameter.numel();
        EXPECT_EQ(parameter.device(), features.device());
        ASSERT_TRUE(parameter.grad().defined());
        EXPECT_TRUE(parameter.grad().isfinite().all().item<bool>());
    }
    EXPECT_EQ(count, (14 + 1) * 5 + (5 + 1) * 5 + (5 + 1) * 7 + (5 + 1));
}

TEST(Neural, NetworkReturnsRawPolicyScoresAndSquashesOnlyTheValue) {
    at::NoGradGuard no_grad;
    PolicyValueNetwork network(PolicyValueOptions{.holes = 7, .hidden_width = 2, .hidden_depth = 1});
    for (auto& parameter : network->parameters()) {
        parameter.fill_(-2);
    }

    // On an empty board the hidden bias is -2. ReLU zeros it, leaving only the head biases.
    const auto features = encode_board(MctsPosition{Board<HexGeometry<1>>{}, Side::first});
    const auto [logits, value] = network->forward(features);
    EXPECT_TRUE(logits.eq(-2).all().item<bool>());
    EXPECT_NEAR(value.item<float>(), std::tanh(-2.0), 1e-6);
}

TEST(Neural, NetworkRejectsInvalidArchitectureDimensions) {
    for (const auto options : {PolicyValueOptions{.holes = 0},
                               PolicyValueOptions{.hidden_width = -1},
                               PolicyValueOptions{.hidden_depth = 0}}) {
        EXPECT_THROW(PolicyValueNetwork{options}, std::invalid_argument);
    }
}

} // namespace
} // namespace pretahovana::neural
