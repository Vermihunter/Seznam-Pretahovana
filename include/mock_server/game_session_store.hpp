#pragma once

#include <core/board.hpp>
#include <mock_server/move_timing.hpp>
#include <protocol/game.hpp>

#include <chrono>
#include <functional>
#include <mutex>
#include <unordered_map>

namespace pretahovana::mock_server {

// Authoritative state for one local game. Board ownership uses absolute sides.
struct GameSession {
    Board<> board;
    Side you_are = Side::first;
    int level = 1;
    MoveTiming timing;
    std::vector<protocol::Move> history;
    std::optional<std::chrono::steady_clock::time_point> deadline;
    std::chrono::system_clock::time_point created_at = std::chrono::system_clock::now();
    std::chrono::steady_clock::time_point started_at = std::chrono::steady_clock::now();
    std::optional<std::chrono::system_clock::time_point> finished_at;
    protocol::GameStatus status = protocol::GameStatus::playing;

    // Each accepted move fills exactly one hole, including opening moves.
    int ply() const { return std::popcount(board.occupancy()); }
    // Match scoring forfeits the client stones on timeout; board counts remain available.
    int awarded_stones() const {
        return status == protocol::GameStatus::lost_on_time ? 0 : board.stone_count(you_are);
    }
};

class GameSessionStore {
public:
    // Return an opaque ID, or nullopt when the shared active-game limit is full.
    std::optional<std::string> create(GameSession initial = {});

    // Return a snapshot, including finished games, or nullopt for an unknown ID.
    std::optional<GameSession> get(const std::string& id) const;

    // Apply one atomic edit. Return false for an unknown ID. The callback
    // must not re-enter the store. A throwing callback leaves the session intact.
    bool update(const std::string& id, const std::function<void(GameSession&)>& edit);

private:
    // Caller holds index_mutex_ through the capacity check and insertion.
    bool active_game_limit_reached();

    struct Entry {
        explicit Entry(GameSession initial) : session(std::move(initial)) {}
        mutable std::mutex mutex;
        GameSession session;
    };

    // Entries are never erased. Map rehashing preserves their addresses.
    mutable std::mutex index_mutex_;
    std::unordered_map<std::string, Entry> sessions_;
};

} // namespace pretahovana::mock_server
