#include <protocol/types.hpp>

#include <gtest/gtest.h>

namespace pretahovana::protocol {
namespace {

TEST(ProtocolTypesTest, ClientOwnsXWhenPlayingSecond) {
    const CreateGameRequest request{5};
    EXPECT_EQ(request.side, RequestedSide::random);
    const Game game{.you_are = Side::second,
                    .status = GameStatus::playing,
                    .ply = 5,
                    .to_move = ToMove::you,
                    .board = ".....o.....xx.....o...........o......",
                    .stones = {2, 3},
                    .last_moves = {{MoveAuthor::opening, Stone::x, 11, {}, {}}}};
    EXPECT_EQ(game.board[game.last_moves.front().hole], 'x');
    EXPECT_EQ(game.last_moves.front().stone, Stone::x);
    EXPECT_FALSE(game.last_moves.front().ms);
    EXPECT_FALSE(game.moves);
    const MoveRequest move{0, game.ply};
    EXPECT_EQ(move.ply, 5);
}

TEST(ProtocolTypesTest, DistinguishesPendingScoreFromTimeoutAndCompletedMatch) {
    MatchGame playing{2, "game-a", Side::first, GameStatus::playing, std::nullopt};
    MatchGame timeout{2, "game-b", Side::second, GameStatus::lost_on_time, 0};
    EXPECT_FALSE(playing.stones);
    ASSERT_TRUE(timeout.stones);
    EXPECT_EQ(*timeout.stones, 0);
    Next done{std::nullopt, Match{.status = MatchStatus::finished}};
    EXPECT_FALSE(done.game);
    EXPECT_FALSE(done.match.first.avg_stones);
    Error wait{.error = "wait_for_games", .playing = std::vector<std::string>{playing.game}};
    EXPECT_FALSE(wait.game);
    EXPECT_EQ(wait.playing->front(), playing.game);
}

} // namespace
} // namespace pretahovana::protocol
