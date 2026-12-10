#include <mock_server/game_session_store.hpp>
#include <mock_server/game_turn.hpp>

namespace pretahovana::mock_server {

TrainingGameResult GameSessionStore::create_training_game(GameSession initial) {
    std::lock_guard lock(index_mutex_);
    if (training_games_remaining_ == 0) {
        return TrainingGameError::quota_exhausted;
    }

    auto id = insert_game_locked(std::move(initial));
    if (!id) {
        return TrainingGameError::active_limit_reached;
    }

    --training_games_remaining_;
    return std::move(*id);
}

std::optional<std::string> GameSessionStore::create_match_game(GameSession initial) {
    std::lock_guard lock(index_mutex_);
    return insert_game_locked(std::move(initial));
}

std::optional<std::string> GameSessionStore::insert_game_locked(GameSession initial) {
    if (initial.status != protocol::GameStatus::playing && !initial.finished_at) {
        initial.finished_at = std::chrono::system_clock::now();
    }

    if (initial.status == protocol::GameStatus::playing && active_game_limit_reached()) {
        return std::nullopt;
    }

    auto id = std::to_string(sessions_.size() + 1);
    sessions_.try_emplace(id, std::move(initial));
    return id;
}

bool GameSessionStore::active_game_limit_reached() {
    constexpr unsigned max_active_games = 20;
    const auto now = TurnClock::now();
    unsigned active_games = 0;

    for (auto& [id, entry] : sessions_) {
        std::lock_guard session_lock(entry.mutex);
        expire_turn(entry.session, now);
        if (entry.session.status == protocol::GameStatus::playing) {
            ++active_games;
        }

        if (active_games >= max_active_games) {
            return true;
        }
    }

    return false;
}

std::optional<GameSession> GameSessionStore::get(const std::string& id) const {
    std::unique_lock index_lock(index_mutex_);
    const auto it = sessions_.find(id);
    if (it == sessions_.end()) return std::nullopt;
    const auto& entry = it->second;
    index_lock.unlock();

    std::lock_guard lock(entry.mutex);
    return entry.session;
}

bool GameSessionStore::update(const std::string& id, const std::function<void(GameSession&)>& edit) {
    std::unique_lock index_lock(index_mutex_);
    const auto it = sessions_.find(id);
    if (it == sessions_.end()) return false;
    auto& entry = it->second;
    index_lock.unlock();

    std::lock_guard lock(entry.mutex);
    auto next = entry.session;
    edit(next);
    if (next.status != protocol::GameStatus::playing && !next.finished_at)
        next.finished_at = std::chrono::system_clock::now();
    entry.session = std::move(next);
    return true;
}

} // namespace pretahovana::mock_server
