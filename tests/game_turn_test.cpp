#include <mock_server/sessions/game_turn.hpp>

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
TEST(GameTurnTest, AdvertisesLimitButAcceptsThroughGraceBoundary) {
    using namespace std::chrono_literals;
    TurnClock::time_point instant{};
    const Now now = [&] { return instant; };
    auto game = start_game({1, protocol::RequestedSide::first}, "greedy", {}, now);
    ASSERT_EQ(game.deadline, instant + 5s);
    const int hole = std::countr_zero(game.board.legal_moves());
    const auto received = instant + 6s;
    instant = received + 50ms; // Simulate server work before returning the reply.
    EXPECT_EQ(submit_turn(game, {hole, 4}, "greedy", received, now), TurnResult::accepted);
    EXPECT_EQ(game.history[4].ms, 6000);
    EXPECT_EQ(game.deadline, instant + 5s);
}

TEST(GameTurnTest, InvalidMoveKeepsDeadlineAndLateMoveForfeitsWithoutChangingBoard) {
    using namespace std::chrono_literals;
    TurnClock::time_point instant{};
    const Now now = [&] { return instant; };
    auto game = start_game({1, protocol::RequestedSide::first}, "greedy", {100ms, 20ms}, now);
    const auto occupied = game.board.occupancy();
    const int hole = std::countr_zero(game.board.legal_moves());
    ASSERT_GT(game.awarded_stones(), 0);
    EXPECT_EQ(submit_turn(game, {hole, 3}, "greedy", instant + 110ms, now), TurnResult::stale);
    EXPECT_EQ(game.deadline, instant + 100ms);
    instant += 121ms;
    EXPECT_EQ(submit_turn(game, {hole, 4}, "greedy", instant, now), TurnResult::finished);
    EXPECT_EQ(game.status, protocol::GameStatus::lost_on_time);
    EXPECT_EQ(game.awarded_stones(), 0);
    EXPECT_EQ(game.board.occupancy(), occupied);
    EXPECT_EQ(game.history.size(), 4u);
    EXPECT_FALSE(game.deadline);
    EXPECT_EQ(game.finished_at, game.created_at + 120ms);
}

} // namespace
} // namespace pretahovana::mock_server
