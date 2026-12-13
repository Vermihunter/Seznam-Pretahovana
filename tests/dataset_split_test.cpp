#include <training/dataset/dataset_split.hpp>

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include <cstdlib>
#include <map>

namespace pretahovana::training {
namespace {
namespace fs = std::filesystem;
using Geo = HexGeometry<1>;

class DatasetSplitTest : public testing::Test {
protected:
    void SetUp() override {
        auto path = (fs::temp_directory_path() / "pretahovana-split-XXXXXX").string();
        ASSERT_NE(mkdtemp(path.data()), nullptr);
        root = path;
    }
    void TearDown() override {
        if (!root.empty())
            fs::remove_all(root);
    }
    fs::path root;
    void write_source(const std::string& teacher) {
        DatasetWriter<Geo> writer(root / teacher);
        for (unsigned id = 0; id < 10; ++id) {
            const unsigned opening = teacher == "mcts" ? (id + 1) % 10 : id;
            GameMetadata<Geo> meta{.game_id = id, .opening_group = opening, .teacher = teacher};
            TrainingSample<Geo>::Policy policy{};
            policy[0] = 1;
            auto sample = TrainingSample<Geo>::pending(meta, {}, Side::first, policy);
            sample.value = 1;
            writer.add_game(meta, std::array{sample});
        }
        writer.publish();
    }
};

TEST_F(DatasetSplitTest, SharedOpeningsAcrossTeachersStayTogetherAndManifestReplays) {
    write_source("mcts");
    write_source("alpha");
    const auto a = root / "alpha", b = root / "mcts";
    DatasetSplit<Geo> split({b, a}, {.seed = 19, .validation_percent = 20, .test_percent = 10});
    const auto manifest = split.manifest();
    EXPECT_EQ(manifest, DatasetSplit<Geo>({a, b}, split.options()).manifest());
    EXPECT_EQ(manifest,
              DatasetSplit<Geo>::from_manifest(nlohmann::json::parse(manifest.dump())).manifest());
    std::map<std::uint64_t, Partition> groups;
    std::map<Partition, unsigned> counts;
    ASSERT_EQ(split.games().size(), 20u);
    for (const auto& game : split.games()) {
        auto [it, inserted] = groups.emplace(game.metadata.opening_group, game.partition);
        EXPECT_EQ(it->second, game.partition);
        ++counts[game.partition];
        EXPECT_EQ(split.sources().at(game.source).filename().string(), game.metadata.teacher);
    }
    EXPECT_EQ(counts[Partition::train], 14u);
    EXPECT_EQ(counts[Partition::validation], 4u);
    EXPECT_EQ(counts[Partition::test], 2u);
    EXPECT_NE(
        manifest.at("games"),
        DatasetSplit<Geo>({a, b}, {.seed = 88, .validation_percent = 20}).manifest().at("games"));
    auto changed = manifest;
    changed.at("games").at(0)["crc32"] = -1;
    EXPECT_ANY_THROW(DatasetSplit<Geo>::from_manifest(changed));
}

TEST_F(DatasetSplitTest, RejectsIncompatibleGeometryDuplicateInputsAndInvalidPercentages) {
    write_source("small");
    const auto path = root / "small";
    EXPECT_ANY_THROW((DatasetSplit<CompetitionGeometry>({path})));
    EXPECT_ANY_THROW((DatasetSplit<Geo>({path, path / "."})));
    EXPECT_ANY_THROW((DatasetSplit<Geo>({path}, {.validation_percent = 90, .test_percent = 20})));
}
} // namespace
} // namespace pretahovana::training
