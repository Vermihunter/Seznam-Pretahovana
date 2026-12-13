#include <mock_server/sessions/game_turn.hpp>
#include <mock_server/sessions/match_schedule.hpp>

#include <gtest/gtest.h>

#include <set>

namespace pretahovana::mock_server {
namespace {

TEST(MatchScheduleTest, EveryPairReplaysItsOpeningWithSidesSwapped) {
    MatchSession match;
    match.opening_seed = 42;
    const auto finished = [](const std::string&) { return true; };

    for (int index = 0; index < MatchSession::pair_count; ++index) {
        const auto first = next_match_game(match, finished);
        ASSERT_TRUE(first);
        ASSERT_EQ(first->pair, index);
        const Side expected = index % 2 == 0 ? Side::first : Side::second;
        EXPECT_EQ(first->client_side, expected);
        auto& pair = match.pairs[index];
        auto& first_id = expected == Side::first ? pair.as_first : pair.as_second;
        first_id = "first-" + std::to_string(index);

        const auto second = next_match_game(match, finished);
        ASSERT_TRUE(second);
        ASSERT_EQ(second->pair, index);
        EXPECT_NE(first->client_side, second->client_side);
        EXPECT_EQ(first->opening_seed, second->opening_seed);

        const auto game = start_match_game(*first, "greedy");
        const auto replay = start_match_game(*second, "greedy");
        EXPECT_EQ(game.level, 14);
        EXPECT_EQ(replay.you_are, second->client_side);
        ASSERT_EQ(game.history.size(), expected == Side::first ? 4u : 5u);
        ASSERT_EQ(replay.history.size(), expected == Side::first ? 5u : 4u);
        for (int turn = 0; turn < 4; ++turn) {
            EXPECT_EQ(game.history[turn].hole, replay.history[turn].hole);
            EXPECT_EQ(game.history[turn].flipped, replay.history[turn].flipped);
            EXPECT_NE(game.history[turn].stone, replay.history[turn].stone);
        }

        auto& return_id = expected == Side::first ? pair.as_second : pair.as_first;
        return_id = "return-" + std::to_string(index);
    }
    EXPECT_FALSE(next_match_game(match, finished));
}

TEST(MatchScheduleTest, ReadyReturnGameTakesPriorityOverANewPair) {
    MatchSession match;
    match.pairs[0].as_first = "game-a";
    match.pairs[1].as_second = "game-b";
    std::set<std::string> completed;
    const auto finished = [&](const std::string& id) { return completed.contains(id); };

    auto next = next_match_game(match, finished);
    ASSERT_TRUE(next);
    EXPECT_EQ(next->pair, 2);

    completed.insert("game-b");
    next = next_match_game(match, finished);
    ASSERT_TRUE(next);
    EXPECT_EQ(next->pair, 1);
    EXPECT_EQ(next->client_side, Side::first);
}

TEST(MatchScheduleTest, WaitsWhenEveryReturnGameIsBlocked) {
    MatchSession match;
    for (int i = 0; i < MatchSession::pair_count; ++i) {
        auto& pair = match.pairs[i];
        auto& first_id = i % 2 == 0 ? pair.as_first : pair.as_second;
        first_id = std::to_string(i);
    }
    EXPECT_FALSE(next_match_game(match, [](const std::string&) { return false; }));

    match.status = protocol::MatchStatus::finished;
    EXPECT_FALSE(next_match_game(match, [](const std::string&) { return true; }));
}

} // namespace
} // namespace pretahovana::mock_server
