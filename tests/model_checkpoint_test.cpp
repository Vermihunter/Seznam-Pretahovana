#include <neural/inference/board_encoding.hpp>
#include <neural/inference/device.hpp>
#include <neural/inference/torch_policy_value_predictor.hpp>
#include <neural/model/model_checkpoint.hpp>
#include <players/neural/neural_mcts_player.hpp>
#include <players/neural/neural_policy_player.hpp>

#include <ATen/Context.h>
#include <ATen/core/grad_mode.h>
#include <gtest/gtest.h>

#include <cstdlib>
#include <fstream>
#include <limits>

namespace pretahovana::neural {
namespace {
namespace fs = std::filesystem;

class NeuralCheckpoint : public ::testing::Test {
protected:
    fs::path directory;
    fs::path path;
    PolicyValueNetwork network{nullptr};

    void SetUp() override {
        at::manual_seed(42);
        network = PolicyValueNetwork(
            PolicyValueOptions{.holes = 7, .hidden_width = 5, .hidden_depth = 2});
        auto pattern = (fs::temp_directory_path() / "pretahovana-model-XXXXXX").string();
        ASSERT_NE(mkdtemp(pattern.data()), nullptr);
        directory = pattern;
        path = directory / "model.ptc";
    }

    void TearDown() override {
        if (!directory.empty())
            fs::remove_all(directory);
    }
};

TEST_F(NeuralCheckpoint, PolicyPlayerUsesFrozenWeightsAndRejectsIncompatibleGeometry) {
    using Geometry = HexGeometry<1>;
    {
        at::NoGradGuard guard;
        for (auto& parameter : network->parameters())
            parameter.zero_();
        network->named_parameters()["policy.bias"][5].fill_(4);
    }
    save_model_checkpoint(path, *network, "policy-1");
    EXPECT_THROW(load_policy_value_predictor<>(path, c10::kCPU), std::runtime_error);
    auto predictor = load_policy_value_predictor<Geometry>(path, select_device("auto"));
    EXPECT_EQ(predictor->model_id(), "policy-1");
    NeuralPolicyPlayer<Geometry> player(std::move(predictor));
    EXPECT_EQ(player.choose_move({}, Side::second, {}).move, Move{5});
}

TEST_F(NeuralCheckpoint, MctsSearchUsesPriorsFromTheLoadedCheckpoint) {
    using Geometry = HexGeometry<1>;
    {
        at::NoGradGuard guard;
        for (auto& parameter : network->parameters())
            parameter.zero_();
        network->named_parameters()["policy.bias"][5].fill_(4);
    }
    save_model_checkpoint(path, *network, "mcts-1");
    NeuralMctsPlayer<Geometry> player(
        {.uct_exploration = 1.0, .simulation_limit = 3},
        load_policy_value_predictor<Geometry>(path, select_device("auto")));
    const auto result = player.choose_move({}, Side::second, {});
    ASSERT_TRUE(result.mcts);
    EXPECT_EQ(result.mcts->completed_simulations, 3u);
    EXPECT_EQ(result.move, Move{5});
}

TEST_F(NeuralCheckpoint, RestoresIdenticalCpuPredictionsAndArchitecture) {
    at::NoGradGuard guard;
    const auto board = Board<HexGeometry<1>>::from_stones(1, 2).value();
    const auto features = encode_board(MctsPosition{board, Side::second});
    const auto before = network->forward(features);
    network->to(select_device("auto"));
    save_model_checkpoint(path, *network, "epoch-7");
    const auto loaded = load_model_checkpoint(path, 7);
    EXPECT_EQ(loaded.model_id, "epoch-7");
    EXPECT_EQ(loaded.network->options().hidden_width, 5);
    EXPECT_EQ(loaded.network->options().hidden_depth, 2);
    EXPECT_EQ(loaded.network->options().holes, 7);
    for (const auto& p : loaded.network->parameters())
        EXPECT_TRUE(p.device().is_cpu());
    const auto after = loaded.network->forward(features);
    EXPECT_TRUE(before.policy_logits.equal(after.policy_logits));
    EXPECT_TRUE(before.value.equal(after.value));
}

TEST_F(NeuralCheckpoint, RejectsIncompatibleGeometryAndDamagedFiles) {
    save_model_checkpoint(path, *network, "epoch-1");
    EXPECT_THROW(load_model_checkpoint(path, 37), std::exception);
    {
        std::fstream file(path, std::ios::binary | std::ios::in | std::ios::out);
        const auto middle = static_cast<std::streamoff>(fs::file_size(path) / 2);
        file.seekg(middle);
        char byte{};
        file.get(byte);
        file.seekp(middle);
        file.put(static_cast<char>(byte ^ 1));
    }
    EXPECT_THROW(load_model_checkpoint(path, 7), std::exception);
    fs::resize_file(path, 12);
    EXPECT_THROW(load_model_checkpoint(path, 7), std::exception);
}

TEST_F(NeuralCheckpoint, FailedSavePreservesLastPublishedVersion) {
    save_model_checkpoint(path, *network, "epoch-1");
    const auto previous = directory / "previous.ptc";
    fs::create_hard_link(path, previous);
    save_model_checkpoint(path, *network, "epoch-2");
    EXPECT_EQ(load_model_checkpoint(previous, 7).model_id, "epoch-1");
    {
        at::NoGradGuard guard;
        network->parameters().front().fill_(std::numeric_limits<float>::quiet_NaN());
    }
    EXPECT_THROW(save_model_checkpoint(path, *network, "epoch-3"), std::exception);
    EXPECT_EQ(load_model_checkpoint(path, 7).model_id, "epoch-2");
}

} // namespace
} // namespace pretahovana::neural
