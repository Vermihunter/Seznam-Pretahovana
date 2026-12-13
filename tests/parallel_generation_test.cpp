#include <training/dataset/dataset.hpp>
#include <training/self_play/parallel_generation.hpp>

#include <gtest/gtest.h>

#include <cstdlib>
#include <fstream>

namespace pretahovana::training {
namespace {
namespace fs = std::filesystem;
using Geo = HexGeometry<2>;

class ParallelGenerationTest : public testing::Test {
protected:
    void SetUp() override {
        auto pattern = (fs::temp_directory_path() / "pretahovana-workers-XXXXXX").string();
        ASSERT_NE(mkdtemp(pattern.data()), nullptr);
        root = pattern;
    }
    void TearDown() override {
        if (!root.empty())
            fs::remove_all(root);
    }
    fs::path root;
    GenerationOptions options{
        .games = 7,
        .workers = 1,
        .seed = 19,
        .teacher = MctsTeacherOptions{
            .search = {.uct_exploration = 1.4, .simulation_limit = 24, .seed = 71},
            .node_limit = 100,
            .sample_visits = true}};
};

TEST_F(ParallelGenerationTest, WorkerCountDoesNotChangeSeedsOrShards) {
    auto serial = generate_teacher_dataset<Geo>(root / "serial", options);
    EXPECT_EQ(serial.generated, options.games);
    options.workers = 12;
    auto parallel = generate_teacher_dataset<Geo>(root / "parallel", options);
    EXPECT_EQ(parallel.generated, options.games);
    EXPECT_EQ(parallel.samples, options.games * (Geo::board_size - 4));
    TrainingDataset<Geo> a(root / "serial"), b(root / "parallel");
    ASSERT_EQ(a.index().size(), options.games);
    for (const auto& [id, info] : a.index()) {
        EXPECT_EQ(info.crc32, b.index().at(id).crc32);
        const auto game = b.load_game(id);
        EXPECT_EQ(game.metadata.seed, options.seed + id);
        EXPECT_EQ(game.metadata.budget.nodes, 100u);
        EXPECT_EQ(game.metadata.budget.simulations, 24u);
        EXPECT_FALSE(game.metadata.budget.move_time_ms);
    }
}

TEST_F(ParallelGenerationTest, AbruptExitResumesFinishedGamesExactlyOnce) {
    const auto path = root / "resume";
    ASSERT_EXIT(
        {
            generate_teacher_dataset<Geo>(path, options, {},
                                          [](const GenerationProgress& progress) {
                                              if (progress.generated == 2)
                                                  std::_Exit(0);
                                          });
            std::_Exit(1);
        },
        testing::ExitedWithCode(0), "");
    EXPECT_FALSE(fs::exists(path / "manifest.json"));
    auto incompatible = options;
    ++incompatible.seed;
    EXPECT_THROW(generate_teacher_dataset<Geo>(path, incompatible), std::invalid_argument);
    // A previous finalization may already have linked one of the shards.
    fs::create_hard_link(path / ".games/0/0.cbor", path / "0.cbor");
    options.workers = 3;
    const auto result = generate_teacher_dataset<Geo>(path, options);
    EXPECT_EQ(result.resumed, 2u);
    EXPECT_EQ(result.generated, options.games - 2);
    const auto again = generate_teacher_dataset<Geo>(path, options);
    EXPECT_EQ(again.resumed, options.games);
    EXPECT_EQ(again.generated, 0u);
    EXPECT_EQ(again.samples, result.samples);
    auto solver = options;
    std::get<MctsTeacherOptions>(solver.teacher).search.endgame_empties = 1;
    EXPECT_THROW(generate_teacher_dataset<Geo>(path, solver), std::invalid_argument);
    std::ofstream(path / "0.cbor", std::ios::trunc);
    EXPECT_ANY_THROW(generate_teacher_dataset<Geo>(path, options));
}

TEST_F(ParallelGenerationTest, TimeBudgetIsRecordedAndCancellationLeavesOnlyCompletedGames) {
    const auto path = root / "timed";
    options.teacher = AlphaBetaOptions{.max_depth = 2, .node_limit = 4000};
    options.move_time = std::chrono::milliseconds(750);
    std::stop_source stop;
    const auto part =
        generate_teacher_dataset<Geo>(path, options, stop.get_token(), [&](const auto&) {
            // A second process or caller cannot own the output while this run is active.
            EXPECT_THROW(generate_teacher_dataset<Geo>(path, options), std::system_error);
            stop.request_stop();
        });
    EXPECT_EQ(part.generated, 1u);
    EXPECT_FALSE(fs::exists(path / "manifest.json"));
    const auto done = generate_teacher_dataset<Geo>(path, options);
    EXPECT_EQ(done.resumed, 1u);
    const auto budget = TrainingDataset<Geo>(path).load_game(0).metadata.budget;
    EXPECT_EQ(budget.depth, 2u);
    EXPECT_EQ(budget.nodes, 4000u);
    EXPECT_EQ(budget.move_time_ms, 750u);
    EXPECT_FALSE(budget.simulations);
}

TEST_F(ParallelGenerationTest, RejectsInvalidLimitsAndIncompleteGames) {
    const auto path = root / "invalid";
    options.workers = 0;
    EXPECT_THROW(generate_teacher_dataset<Geo>(path, options), std::invalid_argument);
    options.workers = 2;
    options.move_time = std::chrono::milliseconds(0);
    EXPECT_THROW(generate_teacher_dataset<Geo>(path, options), std::invalid_argument);
    options.move_time.reset();
    std::get<MctsTeacherOptions>(options.teacher).node_limit = 1;
    EXPECT_ANY_THROW(generate_teacher_dataset<Geo>(path, options));
    EXPECT_FALSE(fs::exists(path / "manifest.json"));
}
} // namespace
} // namespace pretahovana::training
