#include <mock_server/sessions/match_score.hpp>
#include <mock_server/sessions/match_session_store.hpp>

#include <utility>

namespace pretahovana::mock_server {

MatchCreationResult MatchSessionStore::create(GameSessionStore& games, MatchSession initial) {
    std::lock_guard lock(mutex_);
    for (auto& [id, match] : matches_) {
        if (match.status == protocol::MatchStatus::playing && match.issue_window_closed()) {
            refresh_match_score(match, games, std::chrono::steady_clock::now());
        }
        if (match.status == protocol::MatchStatus::playing) {
            return MatchCreationError::in_progress;
        }
    }
    if (matches_.size() >= allowance_) {
        return MatchCreationError::quota_exhausted;
    }

    const auto id = std::to_string(matches_.size() + 1);
    matches_.emplace(id, std::move(initial));
    return id;
}

std::size_t MatchSessionStore::count() const {
    std::lock_guard lock(mutex_);
    return matches_.size();
}

std::optional<MatchSession> MatchSessionStore::get(const std::string& id) const {
    std::lock_guard lock(mutex_);
    const auto it = matches_.find(id);
    if (it == matches_.end()) {
        return std::nullopt;
    }
    return it->second;
}

bool MatchSessionStore::update(const std::string& id,
                               const std::function<void(MatchSession&)>& edit) {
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
