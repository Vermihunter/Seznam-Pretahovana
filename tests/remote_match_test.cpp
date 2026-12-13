#include <http/competition/remote_match.hpp>
#include <players/classical/greedy_player.hpp>

#include <gtest/gtest.h>

#include <cstdlib>
#include <set>

namespace {
using namespace pretahovana;

TEST(RemoteMatchTest, PlaysAllPairsAndReturnsTheServersFinalScore) {
    const char* url = std::getenv("TEST_MOCK_URL");
    ASSERT_NE(url, nullptr);
    http::ClientConfig config{.base_url = url, .token = "integration-token", .concurrency = 4};
    http::Client client(config);
    const auto fresh = client.create_match();
    const auto result =
        http::run_remote_match(config, fresh.id, [] { return std::make_unique<GreedyPlayer<>>(); });
    const auto& match = result.match;
    EXPECT_EQ(match.id, fresh.id);
    EXPECT_EQ(match.status, protocol::MatchStatus::finished);
    EXPECT_EQ(match.games.finished, 100);
    EXPECT_EQ(match.games.playing, 0);
    EXPECT_EQ(result.unissued_games(), 0);
    ASSERT_TRUE(match.list);
    ASSERT_EQ(match.list->size(), 100u);
    std::set<std::pair<int, protocol::Side>> seats;
    for (const auto& game : *match.list) {
        EXPECT_TRUE(seats.emplace(game.pair, game.you_are).second);
        EXPECT_NE(game.status, protocol::GameStatus::playing);
    }
    EXPECT_EQ(match.stones, client.match(fresh.id).stones);
}

TEST(RemoteMatchTest, ReportsUnissuedGamesAfterTheWindowCloses) {
    const char* url = std::getenv("TEST_MOCK_URL");
    const char* id = std::getenv("TEST_CLOSED_MATCH");
    ASSERT_NE(url, nullptr);
    ASSERT_NE(id, nullptr);
    http::ClientConfig config{.base_url = url, .token = "local-test-token", .concurrency = 2};
    const auto result =
        http::run_remote_match(config, id, [] { return std::make_unique<GreedyPlayer<>>(); });
    EXPECT_EQ(result.match.status, protocol::MatchStatus::finished);
    EXPECT_EQ(result.match.games.playing, 0);
    EXPECT_EQ(result.unissued_games(), 100);
    EXPECT_EQ(result.match.stones, 0);
}
} // namespace
