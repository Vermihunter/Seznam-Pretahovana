#include <core/greedy_player.hpp>
#include <http/client.hpp>
#include <http/remote_game.hpp>

#include <cstdlib>
#include <gtest/gtest.h>

namespace {
using namespace pretahovana;

class FixedPlayer final : public IPlayer<> {
public:
    std::optional<Move> move;
    int calls{};

    SearchResult choose_move(const Board<>&, Side, SearchLimits) override {
        ++calls;
        return {.move = move};
    }
};

TEST(RemoteGameTest, RejectsInvalidChoicesAndReturnsServerTimeout) {
    const char* url = std::getenv("TEST_MOCK_URL");
    ASSERT_NE(url, nullptr);
    http::Client client({.base_url = url, .token = "integration-token"});
    const auto game = client.create_game({1, protocol::RequestedSide::first});

    FixedPlayer player;
    EXPECT_THROW(http::run_remote_game(client, player, game), std::logic_error);
    player.move = Move{255};
    EXPECT_THROW(http::run_remote_game(client, player, game), std::logic_error);

    // With a zero server deadline, the first submitted move receives a timeout.
    GreedyPlayer<> greedy;
    const auto result = http::run_remote_game(client, greedy, game);
    const auto stored = client.game(game.id);
    EXPECT_EQ(result.status, protocol::GameStatus::lost_on_time);
    EXPECT_EQ(result.ply, game.ply);
    EXPECT_EQ(result.board, stored.board);
    EXPECT_EQ(result.stones.you, stored.stones.you);
    EXPECT_EQ(result.stones.owl, stored.stones.owl);

    EXPECT_EQ(http::run_remote_game(client, player, result).status, result.status);
    EXPECT_EQ(player.calls, 2);
}
} // namespace
