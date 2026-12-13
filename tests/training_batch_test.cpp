#include <training/supervised/training_batch.hpp>

#include <gtest/gtest.h>

#include <cstdlib>
#include <set>

namespace pretahovana::neural {
namespace {
namespace fs = std::filesystem;
using namespace training;
using Geo = HexGeometry<1>;

class NeuralTrainingBatch : public testing::Test {
protected:
    void SetUp() override {
        auto path = (fs::temp_directory_path() / "pretahovana-batch-XXXXXX").string();
        ASSERT_NE(mkdtemp(path.data()), nullptr);
        root = path;
        DatasetWriter<Geo> writer(root / "data");
        for (unsigned id = 0; id < 8; ++id) {
            GameMetadata<Geo> meta{.game_id = id, .opening_group = id, .teacher = "mcts"};
            TrainingSample<Geo>::Policy policy{};
            policy[2] = 0.25F;
            policy[5] = 0.75F;
            auto sample = TrainingSample<Geo>::pending(meta, Board<Geo>::from_stones(1, 2).value(),
                                                       Side::second, policy);
            sample.value = -1.0F / 7;
            auto second = sample;
            second.own |= 1U << 4;
            ++second.ply;
            writer.add_game(meta, std::array{sample, second});
        }
        writer.publish();
    }
    void TearDown() override {
        if (!root.empty())
            fs::remove_all(root);
    }
    fs::path root;
};

TEST_F(NeuralTrainingBatch, EvaluationKeepsOrientationAndEmitsFinalPartialBatch) {
    const DatasetSplit<Geo> data({root / "data"}, {.validation_percent = 25, .test_percent = 25});
    for (auto partition : {Partition::validation, Partition::test}) {
        std::vector<std::size_t> sizes;
        std::set<std::pair<std::size_t, unsigned>> seen;
        for_each_batch(data, partition, {.batch_size = 3}, [&](const TrainingBatch& batch) {
            sizes.push_back(batch.rows.size());
            const auto count = static_cast<std::int64_t>(batch.rows.size());
            EXPECT_EQ(batch.features.sizes().vec(), (std::vector<std::int64_t>{count, 14}));
            EXPECT_EQ(batch.legal.sizes().vec(), (std::vector<std::int64_t>{count, 7}));
            EXPECT_EQ(batch.policy.sizes().vec(), (std::vector<std::int64_t>{count, 7}));
            EXPECT_EQ(batch.value.sizes().vec(), (std::vector<std::int64_t>{count, 1}));
            auto features = batch.features.accessor<float, 2>();
            auto legal = batch.legal.accessor<bool, 2>();
            auto policy = batch.policy.accessor<float, 2>();
            auto value = batch.value.accessor<float, 2>();
            for (std::int64_t i = 0; i < count; ++i) {
                const auto [game, ply] = batch.rows[i];
                EXPECT_TRUE(seen.emplace(game, ply).second);
                EXPECT_EQ(data.games().at(game).partition, partition);
                for (int h = 0; h < 7; ++h) {
                    const bool own = h == 1 || (h == 4 && ply == 3);
                    EXPECT_EQ(features[i][h], own);
                    EXPECT_EQ(features[i][7 + h], h == 0);
                    EXPECT_EQ(legal[i][h], !own && h != 0);
                    EXPECT_EQ(policy[i][h], h == 2 ? 0.25F : h == 5 ? 0.75F : 0.0F);
                }
                EXPECT_EQ(value[i][0], -1.0F / 7);
            }
        });
        EXPECT_EQ(sizes, (std::vector<std::size_t>{3, 1}));
        EXPECT_EQ(seen.size(), 4u);
    }
}

TEST_F(NeuralTrainingBatch, CanReadTrainingRowsUnchangedAndSkipEmptyPartitions) {
    const DatasetSplit<Geo> data({root / "data"}, {.validation_percent = 0, .test_percent = 0});
    const BatchOptions raw{.batch_size = 3, .shuffle_buffer = 0, .augment_training = false};
    std::size_t count = 0;
    for_each_batch(data, Partition::train, raw, [&](const TrainingBatch& batch) {
        for (std::size_t i = 0; i < batch.rows.size(); ++i, ++count) {
            EXPECT_EQ(batch.rows[i].game_index, count / 2);
            EXPECT_EQ(batch.rows[i].ply, 2 + count % 2);
            EXPECT_EQ(batch.policy[i].argmax().item<int>(), 5);
        }
    });
    EXPECT_EQ(count, 16u);
    for_each_batch(data, Partition::validation, raw,
                   [](const TrainingBatch&) { FAIL() << "Unexpected batch"; });
}

TEST_F(NeuralTrainingBatch, TrainingShuffleAndAugmentationReplayAndEvaluationCanOptIn) {
    const DatasetSplit<Geo> data({root / "data"}, {.validation_percent = 25, .test_percent = 25});
    BatchOptions options{.batch_size = 3, .shuffle_buffer = 2, .seed = 19};
    const auto run = [&](Partition partition) {
        std::vector<std::tuple<std::size_t, unsigned, int>> trace;
        for_each_batch(data, partition, options, [&](const TrainingBatch& batch) {
            for (std::size_t i = 0; i < batch.rows.size(); ++i) {
                const auto [game, ply] = batch.rows[i];
                trace.emplace_back(game, ply, batch.policy[i].argmax().item<int>());
            }
        });
        return trace;
    };
    const auto train = run(Partition::train);
    ASSERT_EQ(train.size(), 8u);
    EXPECT_EQ(train, run(Partition::train));
    std::set<std::pair<std::size_t, unsigned>> unique;
    for (const auto& [game, ply, hole] : train)
        unique.emplace(game, ply);
    EXPECT_EQ(unique.size(), 8u);
    EXPECT_TRUE(
        std::any_of(train.begin(), train.end(), [](auto row) { return std::get<2>(row) != 5; }));
    ++options.seed;
    EXPECT_NE(train, run(Partition::train));
    const auto validation = run(Partition::validation);
    options.augment_evaluation = true;
    EXPECT_NE(validation, run(Partition::validation));
    options.batch_size = 0;
    EXPECT_THROW(run(Partition::train), std::invalid_argument);
}
} // namespace
} // namespace pretahovana::neural
