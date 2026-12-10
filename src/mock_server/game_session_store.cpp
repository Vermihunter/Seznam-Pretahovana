#include <mock_server/game_session_store.hpp>

namespace pretahovana::mock_server {

std::string GameSessionStore::create(GameSession initial) {
    if (initial.status != protocol::GameStatus::playing && !initial.finished_at)
        initial.finished_at = std::chrono::system_clock::now();
    std::lock_guard lock(index_mutex_);
    auto id = std::to_string(sessions_.size() + 1);
    sessions_.try_emplace(id, std::move(initial));
    return id;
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
