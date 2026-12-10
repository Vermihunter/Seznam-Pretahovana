#include <mock_server/game_turn.hpp>
#include <gtest/gtest.h>

namespace pretahovana::mock_server {
namespace {
TEST(GameTurnTest, SecondSideClientCapturesCornerBeforeOwlReplies) {
    GameSession game;
    game.you_are = Side::second;
    game.board = Board<>::from_stones(1, (1u << 4) | (1u << 5)).value();
    const auto now = std::chrono::steady_clock::now();
    game.deadline = now + std::chrono::milliseconds(4900);
    ASSERT_EQ(submit_turn(game, {1, 3}, "greedy", now), TurnResult::accepted);
    ASSERT_EQ(game.history.size(), 2u);
    EXPECT_EQ(game.history[0].flipped, std::vector<int>{0});
    EXPECT_EQ(game.history[0].stone, protocol::Stone::x);
    EXPECT_EQ(game.history[0].ms, 100);
    EXPECT_EQ(game.history[1].by, protocol::MoveAuthor::owl);
    EXPECT_EQ(game.history[1].stone, protocol::Stone::o);
    EXPECT_FALSE(game.history[1].ms);
}

TEST(GameTurnTest, StopsAfterEitherPlayerFillsBoard) {
    for (int empty : {1, 2}) {
        GameSession game;
        const auto holes = (Bitboard{1} << empty) - 1;
        game.board = Board<>::from_stones(valid_cell_mask ^ holes, 0).value();
        ASSERT_EQ(submit_turn(game, {0, game.ply()}, "greedy", std::chrono::steady_clock::now()),
                  TurnResult::accepted);
        EXPECT_TRUE(game.board.is_terminal());
        EXPECT_EQ(game.history.size(), static_cast<unsigned>(empty));
        EXPECT_EQ(game.status, protocol::GameStatus::won);
        EXPECT_FALSE(game.deadline);
    }
}
} // namespace
} // namespace pretahovana::mock_server
