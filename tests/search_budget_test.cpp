#include <http/client/response.hpp>
#include <http/competition/search_budget.hpp>

#include <gtest/gtest.h>

#include <fstream>

namespace {
using namespace std::chrono;
using namespace pretahovana;

protocol::Game fresh_game() {
    protocol::Game game{};
    game.move_limit_ms = 5000;
    game.deadline = "2026-11-05T12:00:05.000Z";
    const auto wall = sys_days{2026y / November / 5} + 12h;
    game.received_at = protocol::ReceiptTime{steady_clock::time_point{10s}, wall};
    return game;
}

TEST(SearchBudgetTest, SubtractsReserveOnceAndChargesTimeSpentInQueue) {
    auto game = fresh_game();
    const auto stop = http::search_limits(game, 2s).deadline;
    EXPECT_EQ(stop, game.received_at->steady + 3s);
    const auto dequeue_time = game.received_at->steady + 2500ms;
    EXPECT_EQ(stop - dequeue_time, 500ms);
    EXPECT_LE(stop, game.received_at->steady + 4s);
}

TEST(SearchBudgetTest, CapsClockSkewAndAccountsForAnAlreadyRunningTurn) {
    auto game = fresh_game();
    game.received_at->wall -= 1h;
    EXPECT_EQ(http::search_limits(game, 2s).deadline, game.received_at->steady + 3s);
    game.received_at->wall += 1h + 1250ms;
    EXPECT_EQ(http::search_limits(game, 2s).deadline, game.received_at->steady + 1750ms);
    game.received_at->wall += 1h;
    EXPECT_EQ(http::search_limits(game, 2s).deadline, game.received_at->steady);
}

TEST(SearchBudgetTest, ExpiresForInsufficientTimeOrUnusableTimestamps) {
    auto game = fresh_game();
    EXPECT_EQ(http::search_limits(game, 5s).deadline, game.received_at->steady);
    for (const char* invalid : {"", "2026-11-05T12:00:05.Z", "2026-02-31T12:00:05Z"}) {
        game.deadline = invalid;
        EXPECT_EQ(http::search_limits(game, 2s).deadline, game.received_at->steady);
    }
    game.received_at.reset();
    EXPECT_EQ(http::search_limits(game, 2s).deadline, steady_clock::time_point::min());
}

TEST(SearchBudgetTest, QueuedMatchGameKeepsItsHttpReceiptTime) {
    std::ifstream input(std::string(PROTOCOL_FIXTURES_DIR) + "/next.json");
    ASSERT_TRUE(input);
    http::Response response{201, std::string(std::istreambuf_iterator<char>(input), {})};
    response.received_at = *fresh_game().received_at;
    const auto next = response.decode<protocol::Next>();
    ASSERT_TRUE(next.game);
    ASSERT_TRUE(next.game->received_at);
    EXPECT_EQ(next.game->received_at->steady, response.received_at.steady);
    EXPECT_EQ(next.game->received_at->wall, response.received_at.wall);
}
} // namespace
