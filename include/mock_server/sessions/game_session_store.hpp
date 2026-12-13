#pragma once

#include <core/board/board.hpp>
#include <mock_server/sessions/move_timing.hpp>
#include <mock_server/sessions/training_statistics.hpp>
#include <protocol/game.hpp>

#include <chrono>
#include <functional>
#include <mutex>
#include <unordered_map>
#include <variant>

namespace pretahovana::mock_server {

// Authoritative state for one local game. Board ownership uses absolute sides.
struct GameSession {
    Board<> board;
    Side you_are = Side::first;
    int level = 1;
    std::optional<protocol::MatchReference> match;
    MoveTiming timing;
    std::vector<protocol::Move> history;
    std::optional<std::chrono::steady_clock::time_point> deadline;
    std::chrono::system_clock::time_point created_at = std::chrono::system_clock::now();
    std::chrono::steady_clock::time_point started_at = std::chrono::steady_clock::now();
    std::optional<std::chrono::system_clock::time_point> finished_at;
    protocol::GameStatus status = protocol::GameStatus::playing;

    // Each accepted move fills exactly one hole, including opening moves.
    int ply() const {
        return std::popcount(board.occupancy());
    }
    // Match scoring forfeits the client stones on timeout; board counts remain available.
    int awarded_stones() const {
        return status == protocol::GameStatus::lost_on_time ? 0 : board.stone_count(you_are);
    }
};

struct GameOutcome {
    protocol::GameStatus status;
    int stones;
};

enum class TrainingGameError { quota_exhausted, active_limit_reached };
using TrainingGameResult = std::variant<std::string, TrainingGameError>;

class GameSessionStore {
public:
    static constexpr unsigned default_training_budget = 1000;

    explicit GameSessionStore(unsigned training_budget = default_training_budget)
        : training_budget_(training_budget) {}

    // Only successfully created training games consume the budget.
    TrainingGameResult create_training_game(GameSession initial = {});

    // Match games share the active-game limit.
    std::optional<std::string> create_match_game(GameSession initial = {});

    // Resolve a deadline and read the outcome of an already issued game.
    GameOutcome outcome(const std::string& id, std::chrono::steady_clock::time_point now);

    // Refresh expired training games and summarize results by level and client side.
    TrainingStatistics training_statistics();

    std::size_t count() const;

    // Return a snapshot, including finished games, or nullopt for an unknown ID.
    std::optional<GameSession> get(const std::string& id) const;

    // Apply one atomic edit. Return false for an unknown ID. The callback
    // must not re-enter the store. A throwing callback leaves the session intact.
    bool update(const std::string& id, const std::function<void(GameSession&)>& edit);

private:
    enum class GameKind { training, match };

    // Caller holds index_mutex_ through the capacity check and insertion.
    bool active_game_limit_reached();
    std::optional<std::string> insert_game_locked(GameSession initial, GameKind kind);

    const unsigned training_budget_;
    unsigned training_games_issued_ = 0;

    struct Entry {
        Entry(GameSession initial, GameKind kind) : session(std::move(initial)), kind(kind) {}
        mutable std::mutex mutex;
        GameSession session;
        const GameKind kind;
    };

    // Entries are never erased. Map rehashing preserves their addresses.
    mutable std::mutex index_mutex_;
    std::unordered_map<std::string, Entry> sessions_;
};

} // namespace pretahovana::mock_server
