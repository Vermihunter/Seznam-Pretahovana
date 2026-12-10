#include <mock_server/match_session_store.hpp>

#include <utility>

namespace pretahovana::mock_server {

std::string MatchSessionStore::create(MatchSession initial) {
    std::lock_guard lock(mutex_);
    const auto id = std::to_string(matches_.size() + 1);
    matches_.emplace(id, std::move(initial));
    return id;
}

std::optional<MatchSession> MatchSessionStore::get(const std::string& id) const {
    std::lock_guard lock(mutex_);
    const auto it = matches_.find(id);
    if (it == matches_.end()) {
        return std::nullopt;
    }
    return it->second;
}

bool MatchSessionStore::update(const std::string& id, const std::function<void(MatchSession&)>& edit) {
    std::lock_guard lock(mutex_);
    const auto it = matches_.find(id);
    if (it == matches_.end()) {
        return false;
    }

    auto updated = it->second;
    edit(updated);
    it->second = std::move(updated);
    return true;
}

} // namespace pretahovana::mock_server
