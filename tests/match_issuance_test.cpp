#include <mock_server/sessions/game_turn.hpp>
#include <mock_server/sessions/match_issuance.hpp>

#include <gtest/gtest.h>

#include <set>

namespace pretahovana::mock_server {
namespace {

using namespace std::chrono_literals;
constexpr MoveTiming long_turn{1h, 0ms};

TEST(MatchIssuanceTest, WaitsForTheLastGameThenReturnsAStableFinishedMatch) {
    GameSessionStore games;
    MatchSession match;
    std::set<std::string> ids;
    std::string last_id;
    for (int i = 0; i < match.games.total; ++i) {
        const auto result = issue_next_game("cup", match, games, "greedy", long_turn);
        const auto& next = std::get<protocol::Next>(result);
        ASSERT_TRUE(next.game);
        EXPECT_TRUE(ids.insert(next.game->id).second);
        EXPECT_EQ(next.match.games.issued, i + 1);
        EXPECT_EQ(next.match.games.finished, i);
        ASSERT_TRUE(next.game->match);
        EXPECT_EQ(next.game->match->pair, i / 2);
        last_id = next.game->id;
        if (i + 1 < match.games.total) {
            ASSERT_TRUE(games.update(last_id, [](GameSession& game) {
                game.status = protocol::GameStatus::lost_on_time;
            }));
        }
    }

    auto blocked = issue_next_game("cup", match, games, "greedy", long_turn);
    EXPECT_EQ(std::get<WaitForGames>(blocked).playing, std::vector<std::string>{last_id});

    // An expired turn also counts as finished if nobody fetched the game again.
    ASSERT_TRUE(games.update(
        last_id, [](GameSession& game) { game.deadline = std::chrono::steady_clock::now() - 1s; }));
    auto done = std::get<protocol::Next>(issue_next_game("cup", match, games, "greedy", long_turn));
    EXPECT_FALSE(done.game);
    EXPECT_EQ(done.match.status, protocol::MatchStatus::finished);
    EXPECT_EQ(done.match.games.finished, 100);
    EXPECT_EQ(done.match.games.playing, 0);
    EXPECT_EQ(done.match.first.lost_on_time, 50);
    ASSERT_TRUE(done.match.finished_at);

    auto retry =
        std::get<protocol::Next>(issue_next_game("cup", match, games, "greedy", long_turn));
    EXPECT_FALSE(retry.game);
    EXPECT_EQ(retry.match.finished_at, done.match.finished_at);
}

TEST(MatchIssuanceTest, ClosingStopsIssuanceWhileTheLastGameRemainsPlayable) {
    GameSessionStore games;
    MatchSession match;
    auto first =
        std::get<protocol::Next>(issue_next_game("cup", match, games, "greedy", long_turn));
    ASSERT_TRUE(first.game);
    const auto& game = *first.game;
    match.closes_at = MatchSession::Clock::now();

    auto closed = std::get<MatchClosed>(issue_next_game("cup", match, games, "greedy", long_turn));
    EXPECT_EQ(closed.match.games.issued, 1);
    EXPECT_EQ(closed.match.games.playing, 1);
    EXPECT_EQ(closed.match.status, protocol::MatchStatus::playing);
    ASSERT_TRUE(games.update(game.id, [&](GameSession& session) {
        const protocol::MoveRequest move{game.legal_moves.front(), game.ply};
        EXPECT_EQ(submit_turn(session, move, "greedy", TurnClock::now()), TurnResult::accepted);
        // The outstanding game subsequently runs out of its own move time.
        session.deadline = TurnClock::now() - 1s;
    }));

    closed = std::get<MatchClosed>(issue_next_game("cup", match, games, "greedy", long_turn));
    EXPECT_EQ(closed.match.status, protocol::MatchStatus::finished);
    EXPECT_EQ(closed.match.games.finished, 1);
    EXPECT_EQ(closed.match.games.issued, 1);
    EXPECT_EQ(closed.match.first.lost_on_time, 1);
    EXPECT_EQ(closed.match.stones, 0);
    ASSERT_TRUE(closed.match.finished_at);
    auto retry = std::get<MatchClosed>(issue_next_game("cup", match, games, "greedy", long_turn));
    EXPECT_EQ(retry.match.finished_at, closed.match.finished_at);
}

TEST(MatchIssuanceTest, FullTrainingCapacityLeavesTheNextPairAvailable) {
    GameSessionStore games;
    MatchSession match;
    std::string id;
    for (int i = 0; i < 20; ++i) {
        id = std::get<std::string>(games.create_training_game());
    }
    auto full = issue_next_game("cup", match, games, "greedy", long_turn);
    EXPECT_TRUE(std::holds_alternative<ActiveGameLimitReached>(full));
    EXPECT_EQ(match.games.issued, 0);
    EXPECT_FALSE(match.pairs[0].as_first);

    ASSERT_TRUE(
        games.update(id, [](GameSession& game) { game.status = protocol::GameStatus::won; }));
    auto retry =
        std::get<protocol::Next>(issue_next_game("cup", match, games, "greedy", long_turn));
    ASSERT_TRUE(retry.game);
    EXPECT_EQ(match.pairs[0].as_first, retry.game->id);
    EXPECT_EQ(games.training_statistics().games, 20u);
}

} // namespace
} // namespace pretahovana::mock_server
