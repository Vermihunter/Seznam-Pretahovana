#include <http/client/client.hpp>
#include <http/competition/remote_game.hpp>
#include <http/competition/search_budget.hpp>

#include <gtest/gtest.h>

#include <cstdlib>

namespace {
using namespace pretahovana;

class FixedPlayer final : public IPlayer<> {
public:
    std::optional<Move> move;
    int calls{};
    SearchLimits last_limits;

    SearchResult choose_move(const Board<>&, Side, SearchLimits limits) override {
        ++calls;
        last_limits = limits;
        return {.move = move};
    }
};

TEST(RemoteGameTest, SkipsSearchAndReturnsServerTimeout) {
    const char* url = std::getenv("TEST_MOCK_URL");
    ASSERT_NE(url, nullptr);
    http::Client client({.base_url = url, .token = "integration-token"});
    const auto game = client.create_game({1, protocol::RequestedSide::first});

    FixedPlayer player;
    // The expired server deadline must bypass even a player that supplies no move.
    const auto result = http::run_remote_game(client, player, game);
    const auto stored = client.game(game.id);
    EXPECT_EQ(result.status, protocol::GameStatus::lost_on_time);
    EXPECT_EQ(result.ply, game.ply);
    EXPECT_EQ(result.board, stored.board);
    EXPECT_EQ(result.stones.you, stored.stones.you);
    EXPECT_EQ(result.stones.owl, stored.stones.owl);

    EXPECT_EQ(http::run_remote_game(client, player, result).status, result.status);
    EXPECT_EQ(player.calls, 0);
}
TEST(RemoteGameTest, PassesTheDeadlineToSearchAndPlaysLegalFallbacks) {
    using namespace std::chrono_literals;
    const char* url = std::getenv("TEST_MOCK_URL");
    ASSERT_NE(url, nullptr);
    http::ClientConfig config{.base_url = url, .token = "local-test-token"};
    http::Client client(config);
    const auto game = client.create_game({1, protocol::RequestedSide::first});
    FixedPlayer player;
    EXPECT_THROW(http::run_remote_game(client, player, game), std::logic_error);
    EXPECT_EQ(player.last_limits.deadline,
              http::search_limits(game, config.submit_reserve).deadline);
    player.move = Move{255};
    EXPECT_THROW(http::run_remote_game(client, player, game), std::logic_error);
    ASSERT_EQ(player.calls, 2);

    config.submit_reserve = 24h;
    http::Client fallback_client(config);
    const auto result = http::run_remote_game(fallback_client, player, game);
    EXPECT_EQ(result.ply, board_size);
    EXPECT_EQ(player.calls, 2);
    const auto stored = client.game(game.id);
    ASSERT_TRUE(stored.moves);
    ASSERT_GT(stored.moves->size(), game.ply);
    EXPECT_EQ(stored.moves->at(game.ply).hole, game.legal_moves.front());
}
} // namespace
