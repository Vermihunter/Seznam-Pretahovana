#include <mock_server/sessions/game_session_store.hpp>

#include <algorithm>

namespace pretahovana::mock_server {

void LevelStatistics::record(const GameSession& session) {
    ++games;
    switch (session.status) {
    case protocol::GameStatus::playing:
        ++playing;
        break;
    case protocol::GameStatus::won:
        ++won;
        break;
    case protocol::GameStatus::lost:
        ++lost;
        break;
    case protocol::GameStatus::lost_on_time:
        ++lost_on_time;
        break;
    }
    if (session.status != protocol::GameStatus::playing) {
        total_stones += session.awarded_stones();
    }

    for (const auto& move : session.history) {
        if (move.by != protocol::MoveAuthor::you)
            continue;
        ++your_moves;
        if (move.ms) {
            ++timed_moves;
            total_ms += *move.ms;
            max_ms = std::max(max_ms, *move.ms);
        }
    }
}

} // namespace pretahovana::mock_server
