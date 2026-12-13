#include <evaluation/neural/neural_leaf_evaluator.hpp>
#include <neural/inference/device.hpp>
#include <neural/inference/torch_policy_value_predictor.hpp>
#include <players/classical/alpha_beta_player.hpp>
#include <players/neural/neural_value_player.hpp>

#include <ATen/core/grad_mode.h>
#include <gtest/gtest.h>
#include <torch/cuda.h>

#include <cmath>
#include <limits>
#include <vector>

namespace pretahovana::neural {
namespace {

using Geometry = HexGeometry<1>;
using Position = MctsPosition<Geometry>;
using Predictor = TorchPolicyValuePredictor<Geometry>;

// The first feature drives the value head. Hole 1 has twice the prior of any other legal hole.
auto example_network() {
    at::NoGradGuard guard;
    auto network = std::make_unique<PolicyValueNetworkImpl>(
        PolicyValueOptions{.holes = Geometry::board_size, .hidden_width = 1, .hidden_depth = 1});
    auto weights = network->named_parameters();
    for (auto& weight : weights)
        weight.value().zero_();
    weights["trunk.0.weight"][0][0].fill_(1);
    weights["value.weight"].fill_(1);
    weights["policy.bias"][1].fill_(std::log(2.0));
    return network;
}

void check_fixed_weight_predictions(c10::Device device) {
    auto network = example_network();
    const auto* model = network.get();
    Predictor predictor(std::move(network), device, "weights-v1");
    const PolicyValuePredictor<Geometry>& api = predictor;
    EXPECT_EQ(api.model_id(), "weights-v1");
    EXPECT_FALSE(model->is_training());
    std::vector<at::Tensor> before;
    for (const auto& weight : model->parameters())
        before.push_back(weight.detach().clone());

    const auto board = Board<Geometry>::from_stones(1, 64).value();
    for (const auto side : {Side::first, Side::second}) {
        const auto result = api.predict({board, side});
        ASSERT_TRUE(result);
        EXPECT_NEAR(result->value, side == Side::first ? std::tanh(1.0) : 0.0, 1e-6);
        for (int hole = 0; hole < Geometry::board_size; ++hole) {
            double expected = 1.0 / 6;
            if (hole == 1)
                expected = 2.0 / 6;
            if (hole == 0 || hole == 6)
                expected = 0;
            EXPECT_NEAR(result->priors[hole], expected, 1e-6);
        }
    }

    const auto after = model->parameters();
    ASSERT_EQ(after.size(), before.size());
    for (std::size_t i = 0; i < after.size(); ++i) {
        EXPECT_TRUE(after[i].equal(before[i]));
        EXPECT_FALSE(after[i].grad().defined());
    }
}

TEST(Neural, PredictorReturnsLegalPriorsAndSideRelativeValueWithoutChangingWeights) {
    check_fixed_weight_predictions(c10::kCPU);
}

TEST(Neural, CudaPredictorMatchesKnownPolicyAndValue) {
    if (!torch::cuda::is_available())
        GTEST_SKIP() << "CUDA device unavailable";
    check_fixed_weight_predictions(select_device("cuda"));
}

TEST(Neural, BatchedValuesAgreeWithScalarAndDiscardLateResults) {
    const auto board = Board<Geometry>::from_stones(1, 64).value();
    const std::array positions{Position{board, Side::first}, Position{board, Side::second}};
    Predictor predictor(example_network(), select_device("auto"), "batch-test");
    const auto values = predictor.predict_values(positions);
    ASSERT_EQ(values.size(), positions.size());
    EXPECT_NEAR(values[0], std::tanh(1.0), 1e-6);
    EXPECT_EQ(values[1], 0);
    for (std::size_t i = 0; i < values.size(); ++i) {
        EXPECT_NEAR(values[i], predictor.predict(positions[i])->value, 1e-6);
    }
    int checks = 0;
    EXPECT_TRUE(predictor.predict_values(positions, [&] { return ++checks == 2; }).empty());
    EXPECT_TRUE(predictor.predict_values({}).empty());
}

TEST(Neural, ValuePlayerPicksTheSuccessorPreferredByFrozenWeights) {
    auto network = example_network();
    {
        at::NoGradGuard guard;
        auto params = network->named_parameters();
        // On the opponent's turn, a mover stone at hole 4 is in the second plane.
        params["trunk.0.weight"].zero_();
        params["trunk.0.weight"][0][Geometry::board_size + 4].fill_(1);
        params["value.weight"].fill_(-1);
    }
    NeuralValuePlayer<Geometry> player(
        std::make_unique<Predictor>(std::move(network), select_device("auto"), "value-test"));
    EXPECT_EQ(player.choose_move({}, Side::second, {}).move, Move{4});
}

TEST(Neural, AlphaBetaUsesTheValueHeadAtTheDepthLimit) {
    NeuralLeafEvaluator<Geometry> leaf(
        std::make_unique<Predictor>(example_network(), select_device("auto"), "leaf-test"));
    const auto board = Board<Geometry>::from_stones(1, 64).value();
    EXPECT_EQ(alpha_beta_negamax(board, Side::first, 0, leaf).score, 5);
    EXPECT_EQ(alpha_beta_negamax(board, Side::second, 0, leaf).score, 0);
}

TEST(Neural, OrderingAndLeafEvaluationCanShareOneFrozenPredictor) {
    auto model =
        std::make_shared<Predictor>(example_network(), select_device("auto"), "shared-test");
    using Leaf = NeuralLeafEvaluator<Geometry>;
    const AlphaBetaOptions options{.max_depth = 2};
    AlphaBetaPlayer<Geometry, Leaf> standard(options, Leaf(model));
    AlphaBetaPlayer<Geometry, Leaf> guided(options, Leaf(model), model);
    const auto board = Board<Geometry>::from_stones(1, 64).value();
    const auto expected = standard.choose_move(board, Side::second, {});
    const auto actual = guided.choose_move(board, Side::second, {});
    EXPECT_EQ(actual.completed_depth, 2);
    EXPECT_EQ(actual.move, expected.move);
}

TEST(Neural, TerminalPredictionUsesExactMarginAndNeverEvaluatesTheNetwork) {
    auto network = example_network();
    {
        at::NoGradGuard guard;
        network->named_parameters()["value.bias"].fill_(std::numeric_limits<float>::quiet_NaN());
    }
    Predictor predictor(std::move(network), c10::kCPU, "terminal-test");
    const auto full = Board<Geometry>::from_stones(0b0001111, 0b1110000).value();
    for (const auto side : {Side::first, Side::second}) {
        const auto result = predictor.predict({full, side});
        ASSERT_TRUE(result);
        EXPECT_DOUBLE_EQ(result->value, side == Side::first ? 1.0 / 7 : -1.0 / 7);
        for (const double prior : result->priors)
            EXPECT_EQ(prior, 0);
    }
    EXPECT_FALSE(predictor.predict({full, Side::first}, [] { return true; }));
}

TEST(Neural, PredictorRejectsInvalidOutputsEvenAtAnOccupiedHole) {
    const Position position{Board<Geometry>::from_stones(1, 0).value(), Side::first};
    for (const auto name : {"policy.bias", "value.bias"}) {
        auto network = example_network();
        {
            at::NoGradGuard guard;
            network->named_parameters()[name][0].fill_(std::numeric_limits<float>::quiet_NaN());
        }
        Predictor predictor(std::move(network), c10::kCPU, "invalid-test");
        EXPECT_THROW(predictor.predict(position), std::runtime_error);
    }
}

} // namespace
} // namespace pretahovana::neural
