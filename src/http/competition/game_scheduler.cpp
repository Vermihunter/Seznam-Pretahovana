#include <http/competition/game_scheduler.hpp>
#include <http/competition/remote_game.hpp>

#include <condition_variable>
#include <functional>
#include <future>
#include <iterator>
#include <mutex>

namespace pretahovana::http {

namespace {

// Serialize issuance and completion callbacks while workers play their games independently.
class GameIssuance {
public:
    // The scheduler owns the callbacks and stop source until every worker has joined.
    GameIssuance(GameSource& source, GameFinished& on_finished, std::stop_source& shutdown)
        : source_(source), on_finished_(on_finished), shutdown_(shutdown) {}

    // Issue at most one game per call and pause new requests while the server waits for a finish.
    std::optional<protocol::Game> acquire(Client& client) {
        std::unique_lock lock(mutex_);
        try {
            return acquire_locked(client, lock);
        } catch (...) {
            // Stop issuance before releasing the lock on a source failure.
            shutdown_.request_stop();
            throw;
        }
    }

    // Publish the completion under the issuance lock before allowing another request.
    void finish(const protocol::Game& game, const SubmissionTiming& timing) {
        std::lock_guard lock(mutex_);
        if (on_finished_) {
            on_finished_(game, timing);
        }

        --active_;
        waiting_ = false;
        available_.notify_all();
    }

private:
    // Resume issuance after a completion, or return false when cancellation wins the race.
    bool ready_to_issue(std::unique_lock<std::mutex>& lock) {
        if (waiting_) {
            available_.wait(lock, shutdown_.get_token(), [&] { return !waiting_; });
        }

        return !shutdown_.stop_requested();
    }

    // Only an outstanding local game can satisfy the server's request to wait.
    void pause_issuance() {
        if (active_ == 0) {
            throw std::logic_error("No local game can unblock issuance");
        }

        waiting_ = true;
    }

    // Handle the source's three outcomes under the issuance lock: wait, end, or a new game.
    std::optional<protocol::Game> acquire_locked(Client& client,
                                                 std::unique_lock<std::mutex>& lock) {
        while (ready_to_issue(lock)) {
            auto request = source_(client);
            if (std::holds_alternative<WaitForGameCompletion>(request)) {
                pause_issuance();
                continue;
            }

            // An empty response ends issuance for every worker.
            auto& game = std::get<std::optional<protocol::Game>>(request);
            if (!game) {
                shutdown_.request_stop();
                return std::nullopt;
            }

            ++active_;
            return std::move(game);
        }

        return std::nullopt;
    }

    GameSource& source_;
    GameFinished& on_finished_;
    std::stop_source& shutdown_;

    // This mutex guards the outstanding-game count, wait flag and both callbacks.
    std::mutex mutex_;
    std::condition_variable_any available_;
    int active_{};
    bool waiting_{};
};

// Play issued games with one worker-owned player and one reusable HTTP client.
std::vector<protocol::Game> run_worker(const ClientConfig& config,
                                       std::unique_ptr<IPlayer<>> player, GameIssuance& issuance,
                                       const std::stop_source& shutdown) {
    std::vector<protocol::Game> finished;
    try {
        Client client(config);

        // Report each completion before asking the scheduler for another game.
        while (auto game = issuance.acquire(client)) {
            SubmissionTiming timing;
            finished.push_back(run_remote_game(client, *player, std::move(*game), &timing));
            issuance.finish(finished.back(), timing);
        }
    } catch (...) {
        // Wake waiting workers before propagating the failure through the future.
        shutdown.request_stop();
        throw;
    }

    return finished;
}

using WorkerResult = std::future<std::vector<protocol::Game>>;

// Launch one player per worker and collect completed games in launch order.
std::vector<protocol::Game> launch_and_collect_workers(const ClientConfig& config,
                                                       PlayerFactory& make_player,
                                                       GameIssuance& issuance,
                                                       const std::stop_source& shutdown,
                                                       std::vector<WorkerResult>& workers) {
    for (int i = 0; i < config.concurrency && !shutdown.stop_requested(); ++i) {
        auto player = make_player();
        if (!player) {
            throw std::invalid_argument("Player factory returned null");
        }
        workers.push_back(std::async(std::launch::async, run_worker, std::cref(config),
                                     std::move(player), std::ref(issuance), std::cref(shutdown)));
    }

    // Joining in worker order preserves the existing result collection order.
    std::vector<protocol::Game> results;
    for (auto& worker : workers) {
        auto games = worker.get();
        results.insert(results.end(), std::make_move_iterator(games.begin()),
                       std::make_move_iterator(games.end()));
    }
    return results;
}

} // namespace

// Stop issuing games on cancellation or failure, then join workers with games already in flight.
std::vector<protocol::Game> run_remote_games(const ClientConfig& config, PlayerFactory make_player,
                                             GameSource next_game, std::stop_token stop,
                                             GameFinished on_finished) {
    if (config.concurrency < 1 || config.concurrency > 20) {
        throw std::invalid_argument("Game concurrency must be between 1 and 20");
    }
    std::stop_source shutdown;
    // Forward external cancellation to the same stop source used for worker failures.
    std::stop_callback on_stop(stop, [&] { shutdown.request_stop(); });
    GameIssuance issuance(next_game, on_finished, shutdown);

    // Own the futures here so the catch block can stop issuance before their destructors join.
    std::vector<WorkerResult> workers;
    workers.reserve(config.concurrency);
    try {
        return launch_and_collect_workers(config, make_player, issuance, shutdown, workers);
    } catch (...) {
        // Futures from std::async join on destruction, including on launch failure.
        shutdown.request_stop();
        throw;
    }
}

} // namespace pretahovana::http
