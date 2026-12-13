#include <training/dataset/dataset.hpp>
#include <training/self_play/teacher_game.hpp>

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>
#include <zlib.h>

#include <cstdlib>
#include <fstream>

namespace pretahovana::training {
namespace {
namespace fs = std::filesystem;
using Geometry = HexGeometry<4>;
using Sample = TrainingSample<Geometry>;
using Writer = DatasetWriter<Geometry>;
using Reader = TrainingDataset<Geometry>;

class TrainingDatasetTest : public testing::Test {
protected:
    void SetUp() override {
        auto pattern = (fs::temp_directory_path() / "pretahovana-dataset-XXXXXX").string();
        ASSERT_NE(mkdtemp(pattern.data()), nullptr);
        root = pattern;
        dataset = root / "training";
    }

    void TearDown() override {
        if (!root.empty())
            fs::remove_all(root);
    }

    fs::path root, dataset;
    GameMetadata<Geometry> game{.game_id = 42,
                                .opening_group = 8,
                                .seed = UINT64_MAX,
                                .teacher = "neural-mcts",
                                .model = "net-7",
                                .budget = {.simulations = 200, .depth = 8, .move_time_ms = 25}};

    Sample example() const {
        const auto board = Board<Geometry>::from_stones(Bitboard{1} << 60, 2).value();
        Sample::Policy policy{};
        policy[0] = 0.125F;
        policy[17] = 0.875F;
        auto sample = Sample::pending(game, board, Side::second, policy);
        sample.value = -13.0F / Geometry::board_size;
        return sample;
    }

    void publish_one() {
        Writer writer(dataset);
        writer.add_game(game, std::array{example()});
        writer.publish();
    }
};

TEST_F(TrainingDatasetTest, RoundTripsACompletedCompetitionBoardTeacherGame) {
    const MctsTeacherOptions options{
        .search = {.uct_exploration = 1.4, .simulation_limit = 32, .seed = 7}};
    const auto game = collect_teacher_game(42, 19, options);
    ASSERT_TRUE(game);
    DatasetWriter<> writer(dataset);
    writer.add_game(game->metadata, game->samples);
    writer.publish();

    const auto loaded = TrainingDataset<>(dataset).load_game(42);
    ASSERT_EQ(loaded.samples.size(), CompetitionGeometry::board_size - 4);
    EXPECT_EQ(loaded.metadata.teacher, game->metadata.teacher);
    EXPECT_EQ(loaded.metadata.budget.simulations, 32u);
    for (std::size_t i = 0; i < loaded.samples.size(); ++i) {
        ASSERT_TRUE(game->samples[i].policy_simulations);
        EXPECT_EQ(loaded.samples[i].policy_simulations, game->samples[i].policy_simulations);
        EXPECT_EQ(loaded.samples[i].policy, game->samples[i].policy);
        EXPECT_EQ(loaded.samples[i].value, game->samples[i].value);
    }
}

TEST_F(TrainingDatasetTest, ReadsIndividualGamesWithExactTargetsAndMetadata) {
    Writer writer(dataset);
    const auto original = example();
    Sample::Policy opening_policy{};
    opening_policy[3] = 1;
    auto opening = Sample::pending(game, {}, Side::first, opening_policy);
    opening.value = -*original.value;
    writer.add_game(game, std::array{opening, original});
    ++game.game_id;
    game.model.reset();
    writer.add_game(game, std::array{example()});
    writer.publish();

    Reader reader(dataset);
    ASSERT_EQ(reader.index().size(), 2u);
    EXPECT_EQ(reader.index().at(42).samples, 2u);
    EXPECT_FALSE(reader.load_game(43).metadata.model);
    const auto loaded = reader.load_game(42);
    EXPECT_EQ(loaded.metadata.game_id, 42u);
    EXPECT_EQ(loaded.metadata.opening_group, 8u);
    EXPECT_EQ(loaded.metadata.seed, UINT64_MAX);
    EXPECT_EQ(loaded.metadata.teacher, "neural-mcts");
    EXPECT_EQ(loaded.metadata.model, "net-7");
    EXPECT_EQ(loaded.metadata.budget.simulations, 200u);
    EXPECT_FALSE(loaded.metadata.budget.nodes);
    EXPECT_EQ(loaded.metadata.budget.depth, 8u);
    EXPECT_EQ(loaded.metadata.budget.move_time_ms, 25u);
    ASSERT_EQ(loaded.samples.size(), 2u);
    EXPECT_EQ(loaded.samples.front().ply, 0);
    EXPECT_EQ(loaded.samples.front().policy, opening.policy);
    EXPECT_EQ(loaded.samples.front().value, opening.value);
    const auto& sample = loaded.samples.back();
    EXPECT_EQ(sample.game_id, original.game_id);
    EXPECT_EQ(sample.ply, original.ply);
    EXPECT_EQ(sample.to_move, original.to_move);
    EXPECT_EQ(sample.own, original.own);
    EXPECT_EQ(sample.opponent, original.opponent);
    EXPECT_EQ(sample.policy, original.policy);
    EXPECT_FALSE(sample.policy_simulations);
    EXPECT_EQ(sample.value, original.value);
}

TEST_F(TrainingDatasetTest, ReadsVersionOneWithAnUnknownSimulationCount) {
    publish_one();
    const auto shard_path = dataset / "42.cbor";
    auto shard = nlohmann::json::from_cbor(std::ifstream(shard_path, std::ios::binary));
    shard["version"] = 1u;
    shard["samples"][0].erase(6); // Version 1 rows end with the value target.
    const auto bytes = nlohmann::json::to_cbor(shard);
    std::ofstream(shard_path, std::ios::binary)
        .write(reinterpret_cast<const char*>(bytes.data()), bytes.size());

    const auto manifest_path = dataset / "manifest.json";
    auto manifest = nlohmann::json::parse(std::ifstream(manifest_path));
    manifest["version"] = 1u;
    manifest["shards"][0]["bytes"] = bytes.size();
    manifest["shards"][0]["crc32"] = crc32_z(0, bytes.data(), bytes.size());
    std::ofstream(manifest_path) << manifest.dump();

    const auto row = Reader(dataset).load_game(42).samples.at(0);
    EXPECT_EQ(row.policy, example().policy);
    EXPECT_EQ(row.value, example().value);
    EXPECT_FALSE(row.policy_simulations);
}

TEST_F(TrainingDatasetTest, RejectsInvalidRowsBeforePublishingAndAllowsRetry) {
    Writer writer(dataset);
    auto sample = example();
    sample.policy_simulations = 0;
    EXPECT_THROW(writer.add_game(game, std::array{sample}), std::invalid_argument);
    sample.policy_simulations.reset();
    sample.value.reset();
    EXPECT_ANY_THROW(writer.add_game(game, std::array{sample}));
    sample = example();
    ++sample.game_id;
    EXPECT_ANY_THROW(writer.add_game(game, std::array{sample}));
    sample = example();
    EXPECT_ANY_THROW(writer.add_game(game, (std::array{sample, sample})));
    writer.add_game(game, std::array{sample});
    EXPECT_ANY_THROW(writer.add_game(game, std::array{sample}));
    writer.publish();
    EXPECT_EQ(Reader(dataset).index().size(), 1u);
}

TEST_F(TrainingDatasetTest, UnpublishedWritesStayInvisibleAndCannotReplaceAWinner) {
    {
        Writer interrupted(dataset);
        interrupted.add_game(game, std::array{example()});
        EXPECT_FALSE(fs::exists(dataset));
    }
    EXPECT_TRUE(fs::is_empty(root));

    Writer competing(dataset);
    publish_one();
    EXPECT_ANY_THROW(competing.publish());
    EXPECT_EQ(Reader(dataset).load_game(42).samples.size(), 1u);
}

TEST_F(TrainingDatasetTest, AbruptExitLeavesDestinationAvailableForRetry) {
    ASSERT_EXIT(
        {
            Writer interrupted(dataset);
            interrupted.add_game(game, std::array{example()});
            std::_Exit(0); // Simulate process loss before the manifest is published.
        },
        testing::ExitedWithCode(0), "");
    EXPECT_FALSE(fs::exists(dataset));
    publish_one();
    EXPECT_EQ(Reader(dataset).index().size(), 1u);
}

TEST_F(TrainingDatasetTest, DetectsChecksumFailureAndTruncatedShardOnRead) {
    publish_one();
    Reader reader(dataset);
    auto path = dataset / "42.cbor";
    std::fstream bytes(path, std::ios::in | std::ios::out | std::ios::binary);
    char first;
    bytes.get(first);
    bytes.seekp(0);
    bytes.put(static_cast<char>(first ^ 1));
    bytes.close();
    EXPECT_ANY_THROW(reader.load_game(42));
    fs::resize_file(path, fs::file_size(path) - 1);
    EXPECT_ANY_THROW(reader.load_game(42));
}

TEST_F(TrainingDatasetTest, RejectsIncompatibleGeometryAndManifestVersion) {
    publish_one();
    EXPECT_ANY_THROW((TrainingDataset<HexGeometry<1>>{dataset}));
    const auto path = dataset / "manifest.json";
    auto manifest = nlohmann::json::parse(std::ifstream(path));
    manifest["version"] = schema_version + 1;
    std::ofstream(path) << manifest.dump();
    EXPECT_ANY_THROW((Reader{dataset}));
}

} // namespace
} // namespace pretahovana::training
