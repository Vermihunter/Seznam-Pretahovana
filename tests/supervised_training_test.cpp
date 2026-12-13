#include <neural/inference/device.hpp>
#include <neural/model/model_checkpoint.hpp>
#include <training/supervised/supervised_training.hpp>

#include <ATen/core/grad_mode.h>
#include <gtest/gtest.h>

#include <cstdlib>

namespace pretahovana::neural {
namespace {
namespace fs = std::filesystem;
using namespace training;
using Geo = HexGeometry<1>;

class NeuralSupervisedTraining : public testing::Test {
protected:
    void SetUp() override {
        auto path = (fs::temp_directory_path() / "pretahovana-fit-XXXXXX").string();
        ASSERT_NE(mkdtemp(path.data()), nullptr);
        root = path;
    }
    void TearDown() override {
        if (!root.empty())
            fs::remove_all(root);
    }
    fs::path root;

    DatasetSplit<Geo> dataset(const char* name, bool opposing_targets, unsigned validation = 50) {
        const auto path = root / name;
        DatasetWriter<Geo> writer(path);
        for (unsigned id = 0; id < 2; ++id) {
            const bool opposite = opposing_targets && id == 1;
            GameMetadata<Geo> metadata{.game_id = id, .opening_group = id, .teacher = "fixed"};
            TrainingSample<Geo>::Policy target{};
            target[opposite ? 3 : 2] = 1;
            Board<Geo> board;
            Side mover = Side::first;
            std::vector<TrainingSample<Geo>> samples;
            for (std::uint8_t ply = 0; ply < 3; ++ply) {
                auto sample = TrainingSample<Geo>::pending(metadata, board, mover, target);
                sample.value = opposite ? -1.f : 1.f;
                samples.push_back(sample);
                mover = board.play_unchecked(mover, Move{ply});
            }
            writer.add_game(metadata, samples);
        }
        writer.publish();
        return DatasetSplit<Geo>({path}, {.validation_percent = validation, .test_percent = 0});
    }

    PolicyValueNetwork zero_model() {
        at::NoGradGuard guard;
        PolicyValueNetwork model(
            PolicyValueOptions{.holes = Geo::board_size, .hidden_width = 4, .hidden_depth = 1});
        for (auto& parameter : model->parameters())
            parameter.zero_();
        return model;
    }

    SupervisedOptions options() {
        return {.epochs = 5,
                .learning_rate = 0.1,
                .weight_decay = 0,
                .device = select_device("auto"),
                .batches = {
                    .batch_size = 2, .shuffle_buffer = 0, .seed = 19, .augment_training = false}};
    }
};

TEST_F(NeuralSupervisedTraining, LearnsFromPersistedSamplesAndReportsBothSplits) {
    auto data = dataset("aligned", false);
    auto model = zero_model();
    const auto settings = options();
    const auto report = train_supervised(*model, data, settings, root / "best.pt", "tiny");
    ASSERT_EQ(report.epochs.size(), 5u);
    const auto& first = report.epochs.front();
    const auto& last = report.epochs.back();
    EXPECT_EQ(last.training.samples, 3u);
    EXPECT_EQ(last.training.batches, 2u);
    EXPECT_EQ(last.validation.samples, 3u);
    EXPECT_EQ(last.validation.batches, 2u);
    EXPECT_LT(last.validation.policy_loss, first.validation.policy_loss);
    EXPECT_LT(last.validation.value_loss, first.validation.value_loss);
    EXPECT_LT(last.validation.stone_mae, first.validation.stone_mae);
    EXPECT_EQ(last.validation.policy_accuracy, 1);
    EXPECT_EQ(report.best_epoch, 5u);
    const auto best = load_model_checkpoint(root / "best.pt", Geo::board_size);
    EXPECT_EQ(best.model_id, "tiny/epoch-5");
    EXPECT_FALSE(model->parameters().back().detach().eq(0).all().item<bool>());
    EXPECT_TRUE(
        best.network->parameters().back().allclose(model->parameters().back().detach().cpu()));
}

TEST_F(NeuralSupervisedTraining, KeepsEarlierCheckpointWhenTrainingHurtsValidation) {
    auto data = dataset("opposed", true);
    auto model = zero_model();
    const auto report = train_supervised(*model, data, options(), root / "best.pt", "opposed");
    ASSERT_EQ(report.best_epoch, 1u);
    const auto best = load_model_checkpoint(root / "best.pt", Geo::board_size);
    EXPECT_EQ(best.model_id, "opposed/epoch-1");
    EXPECT_GT(report.epochs.back().validation.total_loss,
              report.epochs.front().validation.total_loss);
    EXPECT_FALSE(
        best.network->parameters().back().allclose(model->parameters().back().detach().cpu()));

    // Independently score the saved weights on every held-out position.
    double sum = 0;
    for_each_batch(data, Partition::validation, {.batch_size = 1}, [&](const TrainingBatch& batch) {
        at::NoGradGuard guard;
        sum += policy_value_loss(best.network->forward(batch.features), batch).total.item<double>();
    });
    EXPECT_NEAR(sum / 3, report.epochs.front().validation.total_loss, 1e-5);
}

TEST_F(NeuralSupervisedTraining, RejectsEmptyValidationBeforeUpdatingWeights) {
    auto data = dataset("train-only", false, 0);
    auto model = zero_model();
    EXPECT_THROW(train_supervised(*model, data, options(), root / "best.pt", "empty"),
                 std::invalid_argument);
    EXPECT_TRUE(model->parameters().back().eq(0).all().item<bool>());
    EXPECT_FALSE(fs::exists(root / "best.pt"));
}

} // namespace
} // namespace pretahovana::neural
