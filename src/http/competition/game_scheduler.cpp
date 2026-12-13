#include <http/competition/game_scheduler.hpp>
#include <http/competition/remote_game.hpp>

#include <condition_variable>
#include <future>
#include <iterator>
#include <mutex>

namespace pretahovana::http {

std::vector<protocol::Game> run_remote_games(const ClientConfig& config, PlayerFactory make_player,
                                             GameSource next_game, std::stop_token stop, GameFinished on_finished) {
    if (config.concurrency < 1 || config.concurrency > 20) {
        throw std::invalid_argument("Game concurrency must be between 1 and 20");
    }
    std::stop_source shutdown;
    std::stop_callback on_stop(stop, [&] { shutdown.request_stop(); });
    std::mutex issuance;
    std::condition_variable_any available;
    int active = 0;
    bool waiting = false;

    auto acquire_game = [&](Client& client) -> std::optional<protocol::Game> {
        std::unique_lock lock(issuance);
        try {
            while (!shutdown.stop_requested()) {
                if (waiting) {
                    available.wait(lock, shutdown.get_token(), [&] { return !waiting; });
                    continue;
                }
                auto request = next_game(client);
                if (auto* game = std::get_if<std::optional<protocol::Game>>(&request)) {
                    if (*game) ++active;
                    else shutdown.request_stop();
                    return std::move(*game);
                }
                if (active == 0) throw std::logic_error("No local game can unblock issuance");
                waiting = true;
            }
            return std::nullopt;
        } catch (...) {
            shutdown.request_stop();
            throw;
        }
    };

    auto run_worker = [&](std::unique_ptr<IPlayer<>> player) {
        std::vector<protocol::Game> finished;
        try {
            Client client(config);
            while (auto game = acquire_game(client)) {
                SubmissionTiming timing;
                finished.push_back(run_remote_game(client, *player, std::move(*game), &timing));
                std::lock_guard lock(issuance);
                if (on_finished) on_finished(finished.back(), timing);
                --active;
                waiting = false;
                available.notify_all();
            }
        } catch (...) {
            shutdown.request_stop();
            throw;
        }
        return finished;
    };

    std::vector<std::future<std::vector<protocol::Game>>> workers;
    workers.reserve(config.concurrency);
    try {
        for (int i = 0; i < config.concurrency && !shutdown.stop_requested(); ++i) {
            auto player = make_player();
            if (!player) throw std::invalid_argument("Player factory returned null");
            workers.push_back(std::async(std::launch::async, run_worker, std::move(player)));
        }
        std::vector<protocol::Game> results;
        for (auto& worker : workers) {
            auto games = worker.get();
            results.insert(results.end(), std::make_move_iterator(games.begin()), std::make_move_iterator(games.end()));
        }
        return results;
    } catch (...) {
        // Futures from std::async join on destruction, including on launch failure.
        shutdown.request_stop();
        throw;
    }
}

} // namespace pretahovana::http
