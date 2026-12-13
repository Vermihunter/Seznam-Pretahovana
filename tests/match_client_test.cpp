#include <http/client/client.hpp>
#include <http/competition/remote_game.hpp>
#include <players/classical/greedy_player.hpp>

#include <gtest/gtest.h>

#include <cstdlib>

namespace {
using namespace pretahovana;

TEST(MatchClientTest, IssuesGamesAndReportsPendingAndCompletedMatch) {
    const char* url = std::getenv("TEST_MOCK_URL");
    ASSERT_NE(url, nullptr);
    http::Client client({.base_url = url, .token = "integration-token"});
    const auto match = client.create_match();
    ASSERT_GT(match.games.total, 0);
    EXPECT_THROW(client.next_game("../me"), std::invalid_argument);

    GreedyPlayer<> player;
    for (int i = 0; i < match.games.total; ++i) {
        auto next = client.next_game(match.id);
        ASSERT_TRUE(next.game);
        EXPECT_EQ(next.match.games.issued, i + 1);
        auto& game = *next.game;
        ASSERT_TRUE(game.match);
        ASSERT_EQ(game.match->id, match.id);
        if (i + 1 == match.games.total) {
            try {
                client.next_game(match.id);
                FAIL() << "Expected the server to wait for the last game";
            } catch (const http::HttpError& error) {
                EXPECT_EQ(error.status, 409);
                ASSERT_TRUE(error.details);
                EXPECT_EQ(error.details->error, "wait_for_games");
                ASSERT_TRUE(error.details->playing);
                EXPECT_EQ(*error.details->playing, std::vector<std::string>{game.id});
            }
        }
        const auto result = http::run_remote_game(client, player, game);
        EXPECT_EQ(result.ply, board_size);
        EXPECT_EQ(result.stones.you + result.stones.owl, board_size);
        EXPECT_EQ(result.status, result.stones.you > result.stones.owl
                                     ? protocol::GameStatus::won
                                     : protocol::GameStatus::lost);
    }

    const auto done = client.next_game(match.id);
    EXPECT_FALSE(done.game);
    EXPECT_EQ(done.match.status, protocol::MatchStatus::finished);
    const auto detail = client.match(match.id);
    ASSERT_TRUE(detail.list);
    EXPECT_EQ(detail.list->size(), match.games.total);
    EXPECT_EQ(detail.games.finished, match.games.total);

    const auto listed = client.matches();
    ASSERT_EQ(listed.matches.size(), 1u);
    EXPECT_EQ(listed.matches.front().id, match.id);
    EXPECT_FALSE(listed.matches.front().list);

    const auto newest = client.games(1, {}, 14, "finished");
    ASSERT_EQ(newest.games.size(), 1u);
    ASSERT_TRUE(newest.next);
    const auto older = client.games(1, newest.next, 14, "finished");
    ASSERT_EQ(older.games.size(), 1u);
    EXPECT_NE(newest.games.front().id, older.games.front().id);
    EXPECT_TRUE(client.games(1, {}, 14, "playing").games.empty());

    try {
        client.create_match();
        FAIL() << "Expected exhausted match quota";
    } catch (const http::HttpError& error) {
        EXPECT_EQ(error.status, 403);
        ASSERT_TRUE(error.details);
        EXPECT_EQ(error.details->error, "matches_used_up");
    }
}

TEST(MatchClientTest, PreservesClosedMatchState) {
    const char* url = std::getenv("TEST_MOCK_URL");
    const char* id = std::getenv("TEST_CLOSED_MATCH");
    ASSERT_NE(url, nullptr);
    ASSERT_NE(id, nullptr);
    http::Client client({.base_url = url, .token = "local-test-token"});
    try {
        client.next_game(id);
        FAIL() << "Expected expired match window";
    } catch (const http::HttpError& error) {
        EXPECT_EQ(error.status, 409);
        ASSERT_TRUE(error.details);
        EXPECT_EQ(error.details->error, "match_closed");
        ASSERT_TRUE(error.details->match);
        EXPECT_EQ(error.details->match->id, id);
        EXPECT_EQ(error.details->match->status, protocol::MatchStatus::finished);
    }
}
} // namespace
