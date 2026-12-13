#include <training/reinforcement/replay_buffer.hpp>
#include <training/self_play/teacher_game.hpp>

#include <gtest/gtest.h>

#include <cstdlib>
#include <set>

namespace pretahovana::training {
namespace {
namespace fs = std::filesystem;
using Geo = HexGeometry<2>;
using Buffer = ReplayBuffer<Geo>;
constexpr SplitOptions train_only{.validation_percent = 0, .test_percent = 0};

class ReplayBufferTest : public testing::Test {
protected:
    void SetUp() override {
        auto path = (fs::temp_directory_path() / "pretahovana-replay-XXXXXX").string();
        ASSERT_NE(mkdtemp(path.data()), nullptr);
        root = path;
    }
    void TearDown() override {
        if (!root.empty())
            fs::remove_all(root);
    }

    fs::path dataset(const std::string& name, unsigned first_id, unsigned count,
                     bool neural = false) {
        const auto path = root / name;
        DatasetWriter<Geo> writer(path);
        for (auto id = first_id; id < first_id + count; ++id) {
            auto game = collect_teacher_game<Geo>(
                            id, id, AlphaBetaOptions{.max_depth = 1, .table_bytes = 0})
                            .value();
            if (neural)
                game.metadata.model = name;
            writer.add_game(game.metadata, game.samples);
        }
        writer.publish();
        return path;
    }
    fs::path root;
};

TEST_F(ReplayBufferTest, CapacityEvictsOldestRowsAndResumeDoesNotReinsertThem) {
    const auto source = dataset("teacher", 10, 2);
    DatasetSplit<Geo> split({source}, train_only);
    {
        Buffer buffer(root / "buffer", ReplayOptions{17, 7});
        EXPECT_EQ(buffer.ingest(split, 0), 2u);
        EXPECT_EQ(buffer.size(), 17u); // Game 11's 15 rows, plus the last two from game 10.
    }
    Buffer resumed(root / "buffer");
    EXPECT_EQ(resumed.ingest(split, 9), 0u);
    fs::copy(source, root / "copy", fs::copy_options::recursive);
    EXPECT_EQ(resumed.ingest(DatasetSplit<Geo>({root / "copy"}, train_only), 9), 0u);
    std::set<std::pair<std::uint64_t, unsigned>> seen;
    for (const auto& row : resumed.sample_batch(400, {}, false)) {
        seen.emplace(row.game_id, row.ply);
        EXPECT_TRUE(row.game_id == 11 || (row.game_id == 10 && row.ply >= 17));
    }
    EXPECT_EQ(seen.size(), 17u);
    EXPECT_EQ(TrainingDataset<Geo>(source).load_game(10).samples.size(), 15u);
    EXPECT_THROW(Buffer(root / "buffer"), std::system_error);
}

TEST_F(ReplayBufferTest, MixtureSelectsTeacherLatestAndOlderByGeneration) {
    DatasetSplit<Geo> teacher({dataset("teacher", 1, 1)}, train_only);
    DatasetSplit<Geo> older({dataset("a", 2, 1, true)}, train_only);
    DatasetSplit<Geo> latest({dataset("b", 3, 1, true)}, train_only);
    Buffer buffer(root / "buffer", ReplayOptions{100, 19});
    buffer.ingest(teacher, 99); // Teacher generations do not determine the latest self-play pool.
    buffer.ingest(latest, 3);
    buffer.ingest(older, 2);
    for (const auto& row : buffer.sample_batch(10, {1, 0, 0}))
        EXPECT_EQ(row.game_id, 1u);
    for (const auto& row : buffer.sample_batch(10, {0, 1, 0}))
        EXPECT_EQ(row.game_id, 3u);
    for (const auto& row : buffer.sample_batch(10, {0, 0, 1}))
        EXPECT_EQ(row.game_id, 2u);
    unsigned latest_count = 0;
    for (const auto& row : buffer.sample_batch(1000, {1, 3, 0})) {
        ASSERT_NE(row.game_id, 2u);
        latest_count += row.game_id == 3;
    }
    EXPECT_GT(latest_count, 680u);
    EXPECT_LT(latest_count, 820u);
}

TEST_F(ReplayBufferTest, HeldOutOpeningsStayExcludedAcrossIngestionAndEviction) {
    const auto source = dataset("teacher", 10, 10);
    DatasetSplit<Geo> split({source}, {.seed = 19, .validation_percent = 20, .test_percent = 20});
    std::set<std::uint64_t> training;
    for (const auto& game : split.games())
        if (game.partition == Partition::train)
            training.insert(game.metadata.game_id);
    ASSERT_EQ(training.size(), 6u);
    {
        Buffer buffer(root / "buffer", ReplayOptions{15, 7});
        EXPECT_EQ(buffer.ingest(split, 0), 6u);
        std::set<std::uint64_t> expected_openings;
        for (const auto& game : split.games()) {
            if (game.partition == Partition::train)
                expected_openings.insert(game.metadata.opening_group);
        }
        EXPECT_EQ(Buffer::training_openings(root / "buffer"), expected_openings);
        for (const auto& row : buffer.sample_batch(100))
            EXPECT_TRUE(training.contains(row.game_id));
    }
    Buffer resumed(root / "buffer");
    DatasetSplit<Geo> conflicting({dataset("new-model", 10, 10, true)}, train_only);
    EXPECT_THROW(resumed.ingest(conflicting, 1), std::invalid_argument);
    EXPECT_EQ(resumed.size(), 15u);
    EXPECT_THROW(resumed.sample_batch(1, {0, 1, 0}), std::invalid_argument);
}

TEST_F(ReplayBufferTest, RestartContinuesTheAugmentedBatchSequenceAndFailedReadsDoNotAdvanceIt) {
    const auto source = dataset("teacher", 20, 2);
    DatasetSplit<Geo> split({source}, train_only);
    Buffer reference(root / "reference", ReplayOptions{30, 42});
    reference.ingest(split, 0);
    {
        Buffer replay(root / "buffer", ReplayOptions{30, 42});
        replay.ingest(split, 0);
        replay.sample_batch(11);
        reference.sample_batch(11);
    }
    Buffer replay(root / "buffer");
    const auto expected = reference.sample_batch(64);
    fs::rename(source / "20.cbor", source / "original");
    EXPECT_ANY_THROW(replay.sample_batch(64));
    fs::rename(source / "original", source / "20.cbor");
    const auto actual = replay.sample_batch(64);
    ASSERT_EQ(actual.size(), expected.size());
    for (std::size_t i = 0; i < actual.size(); ++i) {
        EXPECT_EQ(actual[i].game_id, expected[i].game_id);
        EXPECT_EQ(actual[i].ply, expected[i].ply);
        EXPECT_EQ(actual[i].own, expected[i].own);
        EXPECT_EQ(actual[i].opponent, expected[i].opponent);
        EXPECT_EQ(actual[i].policy, expected[i].policy);
        EXPECT_EQ(actual[i].value, expected[i].value);
    }
}

TEST_F(ReplayBufferTest, ReplacingAPublishedDatasetCannotChangeItsReplayTargets) {
    const auto source = dataset("source", 5, 1);
    {
        Buffer buffer(root / "buffer", ReplayOptions{20, 42});
        buffer.ingest(DatasetSplit<Geo>({source}, train_only), 0);
    }
    fs::rename(source, root / "original");
    dataset("source", 5, 1, true); // A valid replacement shard and manifest with the same game ID.
    Buffer resumed(root / "buffer");
    EXPECT_THROW(resumed.sample_batch(1), std::runtime_error);
    EXPECT_THROW(resumed.ingest(DatasetSplit<Geo>({source}, train_only), 1), std::runtime_error);
    fs::rename(source, root / "replacement");
    fs::rename(root / "original", source);
    EXPECT_EQ(resumed.sample_batch(1).front().game_id, 5u);
}

TEST_F(ReplayBufferTest, InvalidSettingsAndPartialExperienceAreRejected) {
    EXPECT_THROW(Buffer(root / "empty", ReplayOptions{0, 42}), std::invalid_argument);
    {
        Buffer buffer(root / "buffer", ReplayOptions{4, 42});
        EXPECT_THROW(buffer.sample_batch(1), std::invalid_argument);
        auto game = collect_teacher_game<Geo>(0, 42, AlphaBetaOptions{.max_depth = 1}).value();
        game.samples.pop_back();
        DatasetWriter<Geo> writer(root / "partial");
        writer.add_game(game.metadata, game.samples);
        writer.publish();
        EXPECT_THROW(buffer.ingest(DatasetSplit<Geo>({root / "partial"}, train_only), 0),
                     std::invalid_argument);
        EXPECT_EQ(buffer.size(), 0u);
        buffer.ingest(DatasetSplit<Geo>({dataset("teacher", 3, 1)}, train_only), 0);
        EXPECT_THROW(buffer.sample_batch(0), std::invalid_argument);
        EXPECT_THROW(buffer.sample_batch(1, {0, 0, 0}), std::invalid_argument);
        EXPECT_THROW(buffer.sample_batch(1, {-1, 1, 1}), std::invalid_argument);
        EXPECT_THROW(buffer.sample_batch(1, {std::numeric_limits<double>::infinity(), 1, 1}),
                     std::invalid_argument);
    }
    EXPECT_THROW(Buffer(root / "buffer", ReplayOptions{8, 42}), std::invalid_argument);
    fs::remove(root / "buffer/sampling.rng");
    EXPECT_THROW(Buffer(root / "buffer"), std::runtime_error);
}
} // namespace
} // namespace pretahovana::training
