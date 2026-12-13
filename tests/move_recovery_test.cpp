#include <http/client/client.hpp>
#include <http/competition/game_log.hpp>
#include <http/competition/move_recovery.hpp>

#include <gtest/gtest.h>

#include <cstdlib>

namespace {
using namespace pretahovana;

TEST(MoveRecoveryTest, RecoversWithoutReplayingAnAcceptedMove) {
    const char* url = std::getenv("TEST_MOCK_URL");
    ASSERT_NE(url, nullptr);
    http::Client client({.base_url = url, .token = "integration-token"});
    auto game = client.create_game({1, protocol::RequestedSide::first});
    // The server first rejects a move, then loses the reply to its retry.
    ASSERT_FALSE(game.legal_moves.empty());
    Move first{static_cast<std::uint8_t>(game.legal_moves.front())};
    http::GameLog log("fault-logs", game.id);
    const auto advanced = http::submit_turn(client, game, first, &log);
    std::ifstream input(std::filesystem::path("fault-logs") / ("game-" + game.id + ".jsonl"));
    std::string line;
    ASSERT_TRUE(std::getline(input, line));
    auto failure = nlohmann::json::parse(line);
    EXPECT_EQ(failure.at("http_status"), 503);
    EXPECT_EQ(failure.at("attempt"), 1);
    ASSERT_TRUE(std::getline(input, line));
    failure = nlohmann::json::parse(line);
    EXPECT_EQ(failure.at("reason"), "transport_error");
    EXPECT_EQ(failure.at("attempt"), 2);
    EXPECT_EQ(advanced.ply, game.ply + 2);
    ASSERT_EQ(advanced.last_moves.size(), 2u);
    EXPECT_EQ(advanced.last_moves.front().hole, first.hole);

    // The next fault is a malformed response before application. Recovery must
    // retry this turn, but stop after its retry also fails.
    ASSERT_FALSE(advanced.legal_moves.empty());
    Move second{static_cast<std::uint8_t>(advanced.legal_moves.front())};
    try {
        http::submit_turn(client, advanced, second);
        FAIL() << "Expected the second failed submission to end recovery";
    } catch (const http::HttpError& error) {
        EXPECT_EQ(error.status, 503);
    }
    EXPECT_EQ(client.game(game.id).ply, advanced.ply);

    // An expired original turn cannot be renewed by a fresh GET.
    auto expired = advanced;
    expired.deadline = "2000-01-01T00:00:00Z";
    EXPECT_THROW(http::submit_turn(client, expired, second), http::HttpError);
    EXPECT_EQ(client.game(game.id).ply, advanced.ply);

    // A real wrong_ply reply contains the newer authoritative position.
    const auto stale = http::submit_turn(client, game, first);
    EXPECT_EQ(stale.board, advanced.board);
    EXPECT_EQ(stale.ply, advanced.ply);
    // A definite rejection is returned directly to the caller.
    try {
        http::submit_turn(client, advanced, first);
        FAIL() << "Expected an occupied-hole rejection";
    } catch (const http::HttpError& error) {
        EXPECT_EQ(error.status, 400);
        ASSERT_TRUE(error.details);
        EXPECT_EQ(error.details->error, "hole_taken");
    }
    EXPECT_EQ(client.game(game.id).ply, advanced.ply);
}
} // namespace
