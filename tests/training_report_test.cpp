#include <cli/remote/train/report.hpp>

#include <gtest/gtest.h>

namespace pretahovana::train {
namespace {
using namespace std::chrono_literals;

TEST(TrainingReportTest, WeightsLatencyBySubmissionsAndAwardsZeroStonesForTimeouts) {
    Report report;
    protocol::Game game{};
    game.level = 3;
    game.you_are = protocol::Side::first;
    game.status = protocol::GameStatus::won;
    game.stones.you = 28;
    report.record(game, {.count = 3, .total = 9000us});

    game.status = protocol::GameStatus::lost_on_time;
    game.stones.you = 10;
    report.record(game, {.count = 1, .total = 7000us});

    game.you_are = protocol::Side::second;
    report.record(game, {});

    const auto json = report.json();
    EXPECT_EQ(json.at("games"), 3);
    EXPECT_EQ(json.at("won"), 1);
    EXPECT_EQ(json.at("lost_on_time"), 2);
    EXPECT_DOUBLE_EQ(json.at("mean_stones").get<double>(), 28.0 / 3);
    EXPECT_EQ(json.at("submissions"), 4);
    EXPECT_EQ(json.at("avg_move_latency_ms"), 4.0);
    const auto& rows = json.at("levels");
    ASSERT_EQ(rows.size(), 2u);
    EXPECT_EQ(rows[0].at("mean_stones"), 14.0);
    EXPECT_EQ(rows[0].at("avg_move_latency_ms"), 4.0);
    EXPECT_EQ(rows[1].at("mean_stones"), 0.0);
    EXPECT_TRUE(rows[1].at("avg_move_latency_ms").is_null());
}

} // namespace
} // namespace pretahovana::train
