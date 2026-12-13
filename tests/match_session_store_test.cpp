#include <mock_server/sessions/game_session_store.hpp>
#include <mock_server/sessions/match_session_store.hpp>

#include <gtest/gtest.h>

#include <future>
#include <stdexcept>
#include <vector>

namespace pretahovana::mock_server {
namespace {

TEST(MatchSessionStoreTest, CreatesAnEmptyCompetitionMatch) {
    GameSessionStore games;
    MatchSessionStore store(2);
    const auto id = std::get<std::string>(store.create(games));
    const auto match = store.get(id);
    ASSERT_TRUE(match);
    EXPECT_EQ(match->status, protocol::MatchStatus::playing);
    EXPECT_EQ(match->pairs.size(), 50u);
    EXPECT_EQ(match->games.total, 100);
    EXPECT_EQ(match->games.issued, 0);
    EXPECT_EQ(match->games.finished, 0);
    EXPECT_EQ(match->games.playing, 0);
    for (const auto& pair : match->pairs) {
        EXPECT_FALSE(pair.as_first);
        EXPECT_FALSE(pair.as_second);
    }
    EXPECT_FALSE(match->first.avg_stones);
    EXPECT_FALSE(match->second.avg_stones);
    EXPECT_EQ(match->closes_at - match->created_at, std::chrono::minutes(100));
    EXPECT_FALSE(match->finished_at);
}

TEST(MatchSessionStoreTest, ConcurrentCreationConsumesOneAllowance) {
    GameSessionStore games;
    MatchSessionStore store(2);
    auto background = std::async(std::launch::async, [&] { return store.create(games); });
    auto first = store.create(games);
    auto second = background.get();
    if (std::holds_alternative<MatchCreationError>(first)) {
        std::swap(first, second);
    }
    ASSERT_TRUE(std::holds_alternative<std::string>(first));
    ASSERT_EQ(second, MatchCreationResult{MatchCreationError::in_progress});
    EXPECT_EQ(store.count(), 1u);

    auto finish = [](MatchSession& match) { match.status = protocol::MatchStatus::finished; };
    ASSERT_TRUE(store.update(std::get<std::string>(first), finish));
    const auto next = std::get<std::string>(store.create(games));
    EXPECT_NE(next, std::get<std::string>(first));
    ASSERT_TRUE(store.update(next, finish));
    EXPECT_EQ(store.create(games), MatchCreationResult{MatchCreationError::quota_exhausted});
    EXPECT_EQ(store.count(), 2u);
}

TEST(MatchSessionStoreTest, PreservesPairIdsResultsAndTimestamps) {
    GameSessionStore games;
    MatchSessionStore store(2);
    const auto id = std::get<std::string>(store.create(games));
    const auto finished_at = MatchSession::Clock::now();
    ASSERT_TRUE(store.update(id, [&](MatchSession& match) {
        match.pairs[0].as_first = "game-a";
        match.pairs[0].as_second = "game-b";
        match.games = {100, 2, 2, 0};
        match.first = {1, 1, 0, 21, 21.0};
        match.second = {1, 0, 1, 0, 0.0};
        match.status = protocol::MatchStatus::finished;
        match.finished_at = finished_at;
    }));

    const auto match = store.get(id).value();
    EXPECT_EQ(match.pairs[0].as_first, "game-a");
    EXPECT_EQ(match.pairs[0].as_second, "game-b");
    EXPECT_EQ(match.games.finished, 2);
    EXPECT_EQ(match.first.stones, 21);
    EXPECT_EQ(match.second.lost_on_time, 1);
    EXPECT_EQ(match.status, protocol::MatchStatus::finished);
    EXPECT_EQ(match.finished_at, finished_at);
}

TEST(MatchSessionStoreTest, FailedEditsLeaveTheMatchIntact) {
    GameSessionStore games;
    MatchSessionStore store(2);
    const auto id = std::get<std::string>(store.create(games));
    EXPECT_FALSE(store.get("absent"));
    EXPECT_FALSE(store.update("absent", [](MatchSession&) { FAIL(); }));

    EXPECT_THROW(store.update(id,
                              [](MatchSession& match) {
                                  match.pairs[0].as_first = "unissued";
                                  throw std::runtime_error("edit failed");
                              }),
                 std::runtime_error);
    EXPECT_FALSE(store.get(id).value().pairs[0].as_first);
}

TEST(MatchSessionStoreTest, ConcurrentEditsPreserveEveryIssuedGame) {
    GameSessionStore games;
    MatchSessionStore store(2);
    const auto id = std::get<std::string>(store.create(games));
    std::vector<std::future<bool>> updates;
    for (int i = 0; i < 10; ++i) {
        updates.push_back(std::async(std::launch::async, [&, i] {
            return store.update(id, [i](MatchSession& match) {
                match.pairs[i].as_first = std::to_string(i);
                ++match.games.issued;
                ++match.games.playing;
            });
        }));
    }
    for (auto& update : updates) {
        ASSERT_TRUE(update.get());
    }

    const auto match = store.get(id).value();
    EXPECT_EQ(match.games.issued, 10);
    EXPECT_EQ(match.games.playing, 10);
    for (int i = 0; i < 10; ++i) {
        EXPECT_EQ(match.pairs[i].as_first, std::to_string(i));
    }
}

} // namespace
} // namespace pretahovana::mock_server
