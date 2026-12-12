#include <neural/reinforcement.hpp>
#include <neural/model_checkpoint.hpp>
#include <neural/device.hpp>
#include <training/teacher_game.hpp>

#include <gtest/gtest.h>
#include <cstdlib>

namespace pretahovana::neural {
namespace {
namespace fs = std::filesystem;

class ReinforcementTest : public testing::Test {
protected:
    void SetUp() override {
        auto path = (fs::temp_directory_path() / "pretahovana-reinforce-XXXXXX").string();
        ASSERT_NE(mkdtemp(path.data()), nullptr);
        root = path;
        run = root / "run";
        initial = root / "initial.pt";
        PolicyValueNetworkImpl model({.hidden_width = 8, .hidden_depth = 1});
        save_model_checkpoint(initial, model, "baseline");
        options.self_play.search = {.uct_exploration = 1.4, .simulation_limit = 3, .seed = 19};
        options.iterations = 2;
        options.training_steps = 3;
        options.batch_size = 8;
    }
    void TearDown() override { if (!root.empty()) fs::remove_all(root); }
    fs::path root, run, initial;
    ReinforcementOptions options;
};

TEST_F(ReinforcementTest, FrozenChampionGeneratesAndOnlyEvaluatedCandidatesAdvance) {
    const auto original = load_model_checkpoint(initial);
    const auto first = run_reinforcement(run, initial, options);
    ASSERT_EQ(first.size(), 1u);
    EXPECT_FALSE(first.front().promoted.has_value());
    EXPECT_FALSE(fs::exists(run / "iteration-2"));
    EXPECT_EQ(first.front().generated_positions, 33u);
    EXPECT_EQ(first.front().training.batches, 3u);
    EXPECT_EQ(first.front().training.samples, 24u);
    EXPECT_TRUE(std::isfinite(first.front().training.total_loss));
    const auto candidate = load_model_checkpoint(first.front().candidate);
    EXPECT_EQ(load_model_checkpoint(initial).payload_crc32, original.payload_crc32);
    const auto original_weights = original.network->named_parameters();
    bool changed = false;
    for (const auto& weight : candidate.network->named_parameters()) {
        if (!weight.value().equal(original_weights[weight.key()])) changed = true;
    }
    EXPECT_TRUE(changed);

    // Cancel at the evaluation boundary, then retry with the already-published candidate.
    std::stop_source stop;
    auto interrupted = run_reinforcement(run, initial, options, [&](const auto&, auto) {
        stop.request_stop();
        return true;
    }, stop.get_token());
    EXPECT_FALSE(interrupted.front().promoted.has_value());
    EXPECT_FALSE(fs::exists(run / "iteration-1/evaluated.json"));
    const auto stamp = fs::last_write_time(first.front().candidate);
    unsigned calls = 0;
    const auto done = run_reinforcement(run, initial, options, [&](const auto& current, auto) {
        ++calls;
        return current.iteration == 1;
    });
    ASSERT_EQ(done.size(), 2u);
    EXPECT_EQ(calls, 2u);
    EXPECT_EQ(done[0].promoted, true);
    EXPECT_EQ(done[1].promoted, false);
    EXPECT_EQ(done[1].champion, first.front().candidate);
    EXPECT_EQ(done[1].replay_positions, 66u);
    EXPECT_EQ(fs::last_write_time(first.front().candidate), stamp);
    const auto game = training::TrainingDataset<>(run / "iteration-2/games").load_game(0);
    EXPECT_EQ(game.metadata.model, candidate.model_id);
    EXPECT_EQ(game.metadata.seed, options.seed + 1);

    // Extending the run uses the last approved model, and skips both completed evaluations.
    ++options.iterations;
    const auto extended = run_reinforcement(run, initial, options);
    ASSERT_EQ(extended.size(), 3u);
    EXPECT_EQ(extended.back().champion, first.front().candidate);
    EXPECT_FALSE(extended.back().promoted.has_value());
    EXPECT_EQ(load_model_checkpoint(initial).payload_crc32, original.payload_crc32);
}

TEST_F(ReinforcementTest, ReplayingAnUnpublishedTrainingPhaseReproducesWeightsAndMetrics) {
    const auto result = run_reinforcement(run, initial, options).front();
    const auto expected = load_model_checkpoint(result.candidate);
    const auto shard = run / "iteration-1/games/0.cbor";
    const auto stamp = fs::last_write_time(shard);
    fs::remove(run / "iteration-1/trained.json");
    const auto retry = run_reinforcement(run, initial, options).front();
    const auto actual = load_model_checkpoint(retry.candidate);
    EXPECT_EQ(fs::last_write_time(shard), stamp);
    EXPECT_EQ(retry.training.total_loss, result.training.total_loss);
    const auto weights = expected.network->named_parameters();
    for (const auto& parameter : actual.network->named_parameters()) {
        EXPECT_TRUE(parameter.value().equal(weights[parameter.key()]));
    }
    ++options.training_steps;
    EXPECT_THROW(run_reinforcement(run, initial, options), std::invalid_argument);
}

TEST_F(ReinforcementTest, TeacherHoldoutsRemainExcludedFromGeneratedReplay) {
    training::DatasetWriter<> writer(root / "teacher");
    for (unsigned id = 0; id < 2; ++id) {
        auto game = training::collect_teacher_game<>(id, options.seed + id,
            AlphaBetaOptions{.max_depth = 1, .table_bytes = 0}).value();
        writer.add_game(game.metadata, game.samples);
    }
    writer.publish();
    training::DatasetSplit<> teachers({root / "teacher"}, {.validation_percent = 50, .test_percent = 0});
    options.games = 2;
    options.mix = {.teacher = 0, .latest = 1, .older = 0};
    const auto report = run_reinforcement(run, initial, options, {}, {}, &teachers);
    ASSERT_EQ(report.size(), 1u);
    EXPECT_EQ(report[0].generated_positions, 66u);
    EXPECT_EQ(report[0].replay_positions, 66u); // One training opening, once per data source.
}

} // namespace
} // namespace pretahovana::neural
