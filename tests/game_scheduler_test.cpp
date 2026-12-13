#include <http/competition/game_scheduler.hpp>
#include <players/classical/greedy_player.hpp>

#include <gtest/gtest.h>

#include <array>
#include <condition_variable>
#include <cstdlib>
#include <fstream>
#include <future>
#include <mutex>
#include <set>
#include <thread>

namespace {
using namespace pretahovana;
using namespace std::chrono_literals;

class GameSchedulerTest : public ::testing::Test {
protected:
    void SetUp() override {
        const char* url = std::getenv("TEST_MOCK_URL");
        ASSERT_NE(url, nullptr);
        config.base_url = url;
        config.token = "integration-token";
        config.concurrency = http::client_config().concurrency;
        ASSERT_EQ(config.concurrency, 2);
    }
    http::ClientConfig config;
};

struct SearchProbe {
    std::mutex mutex;
    std::condition_variable ready;
    std::array<std::thread::id, 2> owners;
    int started{};
};

// Hold each player's first search until both workers are playing a game.
class ProbedPlayer final : public IPlayer<> {
public:
    ProbedPlayer(SearchProbe& probe, int index) : probe_(probe), index_(index) {}

    SearchResult choose_move(const Board<>& board, Side side, SearchLimits limits) override {
        {
            std::unique_lock lock(probe_.mutex);
            auto& owner = probe_.owners.at(index_);
            if (owner == std::thread::id{}) {
                owner = std::this_thread::get_id();
                ++probe_.started;
                probe_.ready.notify_all();
                if (!probe_.ready.wait_for(lock, 2s, [&] { return probe_.started == 2; })) {
                    throw std::runtime_error("Expected two simultaneous games");
                }
            }
            EXPECT_EQ(owner, std::this_thread::get_id());
        }
        return greedy_.choose_move(board, side, limits);
    }

private:
    SearchProbe& probe_;
    int index_;
    GreedyPlayer<> greedy_;
};

TEST_F(GameSchedulerTest, RunsTwoGamesAtOnceWithIsolatedWorkersAndRefillsSlots) {
    config.log_directory = "concurrent-game-logs";
    SearchProbe probe;
    int players = 0;
    int issued = 0;
    std::set<const http::Client*> clients;
    auto source = [&](http::Client& client) -> std::optional<protocol::Game> {
        clients.insert(&client);
        if (issued == 4)
            return std::nullopt;
        ++issued;
        return client.create_game({1});
    };
    const auto games = http::run_remote_games(
        config, [&] { return std::make_unique<ProbedPlayer>(probe, players++); }, source);

    EXPECT_EQ(players, 2);
    EXPECT_EQ(clients.size(), 2u);
    EXPECT_NE(probe.owners[0], probe.owners[1]);
    ASSERT_EQ(games.size(), 4u);
    std::set<std::string> ids;
    for (const auto& game : games) {
        ids.insert(game.id);
        std::ifstream log(config.log_directory / ("game-" + game.id + ".jsonl"));
        ASSERT_TRUE(log.is_open());
        int choices = 0;
        int resolved = 0;
        nlohmann::json record;
        for (std::string line; std::getline(log, line);) {
            EXPECT_EQ(line.find(config.token), std::string::npos);
            record = nlohmann::json::parse(line);
            EXPECT_EQ(record.at("game_id"), game.id);
            if (record.at("event") == "move_chosen") {
                ++choices;
                EXPECT_TRUE(record.at("hole").is_number_integer());
                EXPECT_TRUE(record.at("ply").is_number_integer());
                EXPECT_GT(record.at("nodes_visited").get<int>(), 0);
                EXPECT_GE(record.at("search_us").get<int>(), 0);
            }
            if (record.at("event") == "turn_resolved") {
                ++resolved;
                EXPECT_GE(record.at("latency_us").get<int>(), 0);
            }
        }
        EXPECT_GT(choices, 0);
        EXPECT_EQ(resolved, choices);
        EXPECT_EQ(record.at("event"), "game_finished");
        EXPECT_EQ(game.ply, board_size);
    }
    EXPECT_EQ(ids.size(), 4u);
}

TEST_F(GameSchedulerTest, WaitsForACompletionBeforeRequestingAgain) {
    std::promise<void> wait_requested;
    class WaitingPlayer final : public IPlayer<> {
    public:
        explicit WaitingPlayer(std::shared_future<void> ready) : ready_(std::move(ready)) {}
        SearchResult choose_move(const Board<>& board, Side side, SearchLimits limits) override {
            if (ready_.wait_for(2s) != std::future_status::ready) {
                throw std::runtime_error("Second worker never requested a game");
            }
            return greedy_.choose_move(board, side, limits);
        }

    private:
        std::shared_future<void> ready_;
        GreedyPlayer<> greedy_;
    };
    const auto ready = wait_requested.get_future().share();
    std::string first_id;
    int requests = 0;
    auto source = [&](http::Client& client) -> http::GameRequest {
        ++requests;
        if (requests == 1) {
            auto game = client.create_game({1});
            first_id = game.id;
            return game;
        }
        if (requests == 2) {
            wait_requested.set_value();
            return http::WaitForGameCompletion{};
        }
        EXPECT_NE(client.game(first_id).status, protocol::GameStatus::playing);
        return std::nullopt;
    };
    const auto games = http::run_remote_games(
        config, [&] { return std::make_unique<WaitingPlayer>(ready); }, source);
    EXPECT_EQ(requests, 3);
    ASSERT_EQ(games.size(), 1u);
    EXPECT_EQ(games.front().id, first_id);
}

TEST_F(GameSchedulerTest, StopDrainsIssuedGameAndPreventsNewRequests) {
    std::stop_source stop;
    int requests = 0;
    const auto games = http::run_remote_games(
        config, [] { return std::make_unique<GreedyPlayer<>>(); },
        [&](http::Client& client) {
            ++requests;
            auto game = client.create_game({1});
            stop.request_stop();
            return game;
        },
        stop.get_token());
    EXPECT_EQ(requests, 1);
    ASSERT_EQ(games.size(), 1u);
    EXPECT_EQ(games.front().ply, board_size);
    EXPECT_TRUE(http::run_remote_games(config, {}, {}, stop.get_token()).empty());
}

TEST_F(GameSchedulerTest, ReportsIssuanceFailureAfterDrainingOtherWorkers) {
    std::string issued;
    auto source = [&](http::Client& client) {
        if (!issued.empty())
            throw std::runtime_error("Issuance failed");
        auto game = client.create_game({1});
        issued = game.id;
        return game;
    };
    EXPECT_THROW(http::run_remote_games(
                     config, [] { return std::make_unique<GreedyPlayer<>>(); }, source),
                 std::runtime_error);
    ASSERT_FALSE(issued.empty());
    EXPECT_EQ(http::Client(config).game(issued).ply, board_size);
}

TEST_F(GameSchedulerTest, RejectsInvalidWorkerCountsAndAcceptsTwenty) {
    for (int count : {0, 21}) {
        config.concurrency = count;
        EXPECT_THROW(http::run_remote_games(config, {}, {}), std::invalid_argument);
    }
    config.concurrency = 20;
    int requests = 0;
    auto games = http::run_remote_games(
        config, [] { return std::make_unique<GreedyPlayer<>>(); },
        [&](http::Client&) {
            ++requests;
            return std::nullopt;
        });
    EXPECT_TRUE(games.empty());
    EXPECT_EQ(requests, 1);
}
} // namespace
