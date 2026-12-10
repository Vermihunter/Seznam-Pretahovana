#include <http/client.hpp>
#include <protocol/json/training.hpp>

#include <gtest/gtest.h>
#include <cstdlib>

namespace {
using namespace pretahovana;

TEST(TrainingClientTest, ReadsRulesAndAccountAndCreatesAndRetrievesAGame) {
    const char* url = std::getenv("TEST_MOCK_URL");
    ASSERT_NE(url, nullptr);
    http::Client guest({.base_url = url});
    const auto rules = guest.rules();
    EXPECT_EQ(rules.holes.size(), 37u);
    EXPECT_EQ(rules.min_level, 1);
    EXPECT_EQ(rules.max_level, 13);

    http::Client client({.base_url = url, .token = "integration-token"});
    EXPECT_EQ(client.me().games, 0);
    EXPECT_THROW(client.create_game({0}), std::invalid_argument);
    EXPECT_THROW(client.create_game({14}), std::invalid_argument);
    EXPECT_THROW(client.create_game({1, static_cast<protocol::RequestedSide>(50)}), std::invalid_argument);
    EXPECT_THROW(client.game("../me"), std::invalid_argument);

    const auto created = client.create_game({13, protocol::RequestedSide::second});
    EXPECT_EQ(created.you_are, protocol::Side::second);
    const auto saved = client.game(created.id);
    EXPECT_EQ(saved.id, created.id);
    EXPECT_EQ(saved.board, created.board);
    ASSERT_TRUE(saved.moves);
    EXPECT_EQ(saved.moves->size(), saved.ply);

    const auto account = client.me();
    EXPECT_EQ(account.games, account.max_games);
    ASSERT_EQ(account.levels.size(), 1u);
    EXPECT_EQ(account.levels.front().level, 13);

    try {
        client.create_game({1});
        FAIL() << "Expected exhausted quota";
    } catch (const http::HttpError& error) {
        EXPECT_EQ(error.status, 403);
        ASSERT_TRUE(error.details);
        EXPECT_EQ(error.details->error, "games_used_up");
    }
    try {
        client.game("missing");
        FAIL() << "Expected missing game";
    } catch (const http::HttpError& error) {
        EXPECT_EQ(error.status, 404);
        ASSERT_TRUE(error.details);
        EXPECT_EQ(error.details->error, "no_game");
    }
}

TEST(TrainingClientTest, RejectsIncompleteAccountAndRules) {
    const http::Response account{200, R"({"name":"local","games":0,"max_games":1,"matches":0,"max_matches":1})"};
    EXPECT_THROW(account.decode<protocol::Account>(), http::ProtocolError);
    const http::Response rules{200, R"({"holes":[]})"};
    EXPECT_THROW(rules.decode<protocol::Rules>(), http::ProtocolError);
}
} // namespace
