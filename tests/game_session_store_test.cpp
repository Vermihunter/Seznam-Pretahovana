#include <mock_server/game_session_store.hpp>
#include <mock_server/game_state.hpp>
#include <protocol/json/game.hpp>
#include <gtest/gtest.h>
#include <future>
#include <set>

namespace pretahovana::mock_server {
namespace {

TEST(GameSessionStoreTest, FinishedAndUnknownGamesAreDistinct) {
    GameSessionStore store;
    GameSession initial;
    initial.you_are = Side::second;
    initial.deadline = std::chrono::steady_clock::now();
    const auto id = store.create(initial);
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
    const auto shared = store.create();
    std::vector<std::future<std::string>> tasks;
    for (int i = 0; i < 16; ++i) {
        tasks.push_back(std::async(std::launch::async, [&store, shared, i] {
            auto id = store.create();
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
    auto id = store.create();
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
    auto id = store.create();
    EXPECT_THROW(store.update(id, [](GameSession& s) {
        s.board.play(Side::first, Move{0});
        throw std::runtime_error("edit failed");
    }), std::runtime_error);
    EXPECT_EQ(store.get(id).value().ply(), 0);
}
} // namespace
} // namespace pretahovana::mock_server
