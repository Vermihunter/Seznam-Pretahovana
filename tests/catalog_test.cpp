#include <gtest/gtest.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <replay/catalog.hpp>

namespace {
namespace fs = std::filesystem;
using pretahovana::replay::discover_games;

class Catalog : public testing::Test {
protected:
    fs::path root = fs::temp_directory_path() /
                    ("replay-catalog-" +
                     std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    void SetUp() override {
        ASSERT_TRUE(fs::create_directory(root));
    }
    void TearDown() override {
        fs::remove_all(root);
    }
};

TEST_F(Catalog, SummaryPreservesTimeoutAndDeduplicatesEvents) {
    fs::create_directories(root / "competition/m");
    std::ofstream(root / "competition/m.json")
        << R"({"level":14,"created_at":"2026-12-15","list":[{"game":"a","you_are":"second","status":"lost_on_time","stones":0}]})";
    std::ofstream(root / "competition/m/a.jsonl")
        << R"({"event":"game_started","game_id":"a","timestamp_ms":123,"you_are":"second"}
{"event":"move_chosen","game_id":"a","hole":2}
broken
)";
    std::ofstream(root / "competition/m/b.jsonl")
        << R"({"event":"game_started","game_id":"b","timestamp_ms":456,"you_are":"first"}
{"event":"game_finished","game_id":"b","status":"won","stones":{"you":23}}
)";
    const auto groups = discover_games(root);
    ASSERT_EQ(groups.size(), 1u);
    const auto& games = groups.front().games;
    ASSERT_EQ(games.size(), 2u);
    EXPECT_EQ(games.front().result, "lost_on_time");
    EXPECT_EQ(games.front().stones, 0);
    EXPECT_TRUE(games.front().history.empty());
    EXPECT_EQ(games.back().stones, 23);
    EXPECT_TRUE(games.back().history.empty());
}

TEST_F(Catalog, TrainingGroupsBothSeatsAndKeepsOnlyValidatedReplays) {
    EXPECT_TRUE(discover_games(root).empty());
    const auto player = root / "owl-runs/session/frozen";
    fs::create_directories(player / "first/games");
    fs::create_directories(player / "second/games");
    auto fixture = player / "first/games/full.json";
    fs::copy_file(REPLAY_FIXTURES_DIR "/training.json", fixture);
    std::ofstream(player / "second/games/partial.json")
        << R"({"id":"partial","you_are":"second","status":"lost","stones":{"you":15},"moves":[]})";
    std::ofstream(player / "first/games/bad.json") << "{";
    const auto groups = discover_games(root);
    ASSERT_EQ(groups.size(), 1u);
    EXPECT_EQ(groups.front().name, "frozen");
    ASSERT_EQ(groups.front().games.size(), 2u);
    for (const auto& game : groups.front().games) {
        if (game.seat == "first")
            EXPECT_EQ(game.history, fixture);
        else
            EXPECT_TRUE(game.history.empty());
    }
}

TEST_F(Catalog, CompetitionHistoryEnablesReplayWithoutDuplicatingResult) {
    fs::create_directories(root / "competition/m/games");
    auto fixture = root / "competition/m/games/game.json";
    fs::copy_file(REPLAY_FIXTURES_DIR "/training.json", fixture);
    std::ofstream(root / "competition/m.json")
        << R"({"list":[{"game":"training-example","you_are":"first","status":"won","stones":23}]})";
    const auto groups = discover_games(root);
    ASSERT_EQ(groups.size(), 1u);
    ASSERT_EQ(groups.front().games.size(), 1u);
    EXPECT_EQ(groups.front().games[0].history, fixture);
}
}
