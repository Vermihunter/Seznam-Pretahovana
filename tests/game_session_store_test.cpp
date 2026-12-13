#include <mock_server/sessions/game_session_store.hpp>
#include <mock_server/sessions/game_state.hpp>
#include <protocol/json/game.hpp>

#include <gtest/gtest.h>

#include <barrier>
#include <future>
#include <set>

namespace pretahovana::mock_server {
namespace {

TEST(GameSessionStoreTest, FinishedAndUnknownGamesAreDistinct) {
    GameSessionStore store;
    GameSession initial;
    initial.you_are = Side::second;
    initial.deadline = std::chrono::steady_clock::now();
    const auto id = store.create_match_game(initial).value();
    ASSERT_TRUE(store.update(id, [](GameSession& s) {
        s.board.play(Side::first, Move{0});
        s.history.push_back({protocol::MoveAuthor::owl, protocol::Stone::o, 0, {}, {}});
        s.status = protocol::GameStatus::lost_on_time;
    }));
    const auto game = store.get(id);
    ASSERT_TRUE(game);
    EXPECT_EQ(game->ply(), 1);
    EXPECT_EQ(game->history.size(), 1u);
    EXPECT_EQ(game->you_are, Side::second);
    EXPECT_EQ(game->deadline, initial.deadline);
    EXPECT_EQ(game->status, protocol::GameStatus::lost_on_time);
    EXPECT_FALSE(store.get("absent"));
    EXPECT_FALSE(store.update("absent", [](GameSession&) { FAIL(); }));
}

TEST(GameSessionStoreTest, ConcurrentCreationAndEditsAreIsolated) {
    GameSessionStore store;
    const auto shared = store.create_match_game().value();
    std::vector<std::future<std::string>> tasks;
    for (int i = 0; i < 16; ++i) {
        tasks.push_back(std::async(std::launch::async, [&store, shared, i] {
            auto id = store.create_match_game().value();
            store.update(shared, [i](GameSession& s) {
                s.board.play(Side::first, Move{static_cast<std::uint8_t>(i)});
            });
            return id;
        }));
    }
    std::set<std::string> ids{shared};
    for (auto& task : tasks) {
        auto id = task.get();
        EXPECT_TRUE(ids.insert(id).second);
        EXPECT_EQ(store.get(id).value().ply(), 0);
    }
    EXPECT_EQ(store.get(shared).value().ply(), 16);
}

TEST(GameSessionStoreTest, FinishedDetailsKeepHistoryAndClientTiming) {
    GameSessionStore store;
    auto id = store.create_match_game().value();
    store.update(id, [](GameSession& s) {
        s.history = {{protocol::MoveAuthor::you, protocol::Stone::x, 0, {}, 2'000'000'000},
                     {protocol::MoveAuthor::owl, protocol::Stone::o, 1, {}, {}},
                     {protocol::MoveAuthor::you, protocol::Stone::x, 2, {}, 1'000'000'000}};
        s.board = Board<>::from_stones(5, 2).value();
        s.status = protocol::GameStatus::lost_on_time;
    });
    nlohmann::json result = game_state(id, store.get(id).value(), true);
    EXPECT_EQ(result.at("status"), "lost_on_time");
    EXPECT_TRUE(result.at("to_move").is_null());
    EXPECT_FALSE(result.contains("deadline"));
    EXPECT_TRUE(result.at("legal_moves").empty());
    EXPECT_TRUE(result.contains("finished_at"));
    EXPECT_EQ(result.at("moves").size(), 3u);
    EXPECT_EQ(result.at("last_moves").size(), 1u);
    EXPECT_EQ(result.at("think_ms").at("total"), 3'000'000'000LL);
    EXPECT_EQ(result.at("think_ms").get<protocol::ThinkMs>().total, 3'000'000'000LL);
    EXPECT_EQ(result.at("think_ms").at("max"), 2'000'000'000);
}

TEST(GameSessionStoreTest, FailedEditRollsBack) {
    GameSessionStore store;
    auto id = store.create_match_game().value();
    EXPECT_THROW(store.update(id,
                              [](GameSession& s) {
                                  s.board.play(Side::first, Move{0});
                                  throw std::runtime_error("edit failed");
                              }),
                 std::runtime_error);
    EXPECT_EQ(store.get(id).value().ply(), 0);
}

TEST(GameSessionStoreTest, OnlyOneRequestGetsTheLastSlot) {
    GameSessionStore store;
    for (int i = 0; i < 19; ++i) {
        ASSERT_TRUE(store.create_match_game());
    }

    std::barrier start(2);
    auto request_last_slot = [&] {
        start.arrive_and_wait();
        return store.create_match_game().has_value();
    };
    auto background_request = std::async(std::launch::async, request_last_slot);
    const bool foreground_succeeded = request_last_slot();
    const bool background_succeeded = background_request.get();

    EXPECT_NE(foreground_succeeded, background_succeeded);
    EXPECT_FALSE(store.create_match_game());
}

TEST(GameSessionStoreTest, FinishingAGameFreesOneSlot) {
    GameSessionStore store;
    const auto first = store.create_match_game().value();
    for (int i = 1; i < 20; ++i) {
        ASSERT_TRUE(store.create_match_game());
    }

    ASSERT_TRUE(
        store.update(first, [](GameSession& game) { game.status = protocol::GameStatus::won; }));

    EXPECT_TRUE(store.create_match_game());
    EXPECT_FALSE(store.create_match_game());
    EXPECT_EQ(store.get(first).value().status, protocol::GameStatus::won);
}

TEST(GameSessionStoreTest, AdmissionReclaimsAnUnobservedTimeout) {
    GameSessionStore store;
    for (int i = 0; i < 19; ++i) {
        ASSERT_TRUE(store.create_match_game());
    }

    GameSession expired;
    expired.deadline =
        std::chrono::steady_clock::now() - expired.timing.grace - std::chrono::seconds(1);
    auto id = store.create_match_game(expired).value();
    EXPECT_TRUE(store.create_match_game());
    EXPECT_FALSE(store.create_match_game());
    EXPECT_EQ(store.get(id).value().status, protocol::GameStatus::lost_on_time);
}
TEST(GameSessionStoreTest, OnlyIssuedTrainingGamesConsumeBudget) {
    GameSessionStore store(1);
    const auto first_id = store.create_match_game().value();
    for (int i = 1; i < 20; ++i) {
        ASSERT_TRUE(store.create_match_game());
    }

    EXPECT_EQ(store.create_training_game(),
              TrainingGameResult{TrainingGameError::active_limit_reached});
    store.update(first_id, [](GameSession& game) { game.status = protocol::GameStatus::won; });

    GameSession finished;
    finished.status = protocol::GameStatus::won;
    ASSERT_TRUE(std::holds_alternative<std::string>(store.create_training_game(finished)));
    EXPECT_EQ(store.create_training_game(), TrainingGameResult{TrainingGameError::quota_exhausted});
    EXPECT_TRUE(store.create_match_game());
}

TEST(GameSessionStoreTest, TrainingStatisticsGroupOutcomesAndClientTimes) {
    GameSessionStore store(10);
    GameSession game;
    game.level = 5;
    game.status = protocol::GameStatus::won;
    game.board = Board<>::from_stones(5, 2).value();
    game.history = {{protocol::MoveAuthor::you, protocol::Stone::x, 0, {}, 12},
                    {protocol::MoveAuthor::owl, protocol::Stone::o, 1, {}, {}},
                    {protocol::MoveAuthor::you, protocol::Stone::x, 2, {}, 24}};
    store.create_training_game(game);
    store.create_match_game(game);

    game.history.clear();
    game.status = protocol::GameStatus::lost;
    store.create_training_game(game);
    game.you_are = Side::second;
    store.create_training_game(game);
    store.create_training_game(); // Level 1, still playing.

    const auto stats = store.training_statistics();
    EXPECT_EQ(stats.games, 4u);
    EXPECT_EQ(stats.levels.size(), 3u);
    const auto& first = stats.levels.at({5, Side::first});
    EXPECT_EQ(first.games, 2u);
    EXPECT_EQ(first.won, 1u);
    EXPECT_EQ(first.lost, 1u);
    EXPECT_EQ(first.total_stones, 4u);
    EXPECT_EQ(first.your_moves, 2u);
    EXPECT_EQ(first.timed_moves, 2u);
    EXPECT_EQ(first.total_ms, 36);
    EXPECT_EQ(first.max_ms, 24);
    EXPECT_EQ(stats.levels.at({5, Side::second}).lost, 1u);
    EXPECT_EQ(stats.levels.at({1, Side::first}).playing, 1u);
}

} // namespace
} // namespace pretahovana::mock_server
