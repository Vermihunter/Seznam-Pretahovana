#pragma once

#include <mock_server/sessions/match_session.hpp>

#include <functional>
#include <mutex>
#include <unordered_map>
#include <variant>

namespace pretahovana::mock_server {

class GameSessionStore;

enum class MatchCreationError { in_progress, quota_exhausted };
using MatchCreationResult = std::variant<std::string, MatchCreationError>;

class MatchSessionStore {
public:
    explicit MatchSessionStore(unsigned allowance) : allowance_(allowance) {}

    // Issue a match only when the account has room and no match is playing.
    MatchCreationResult create(GameSessionStore& games, MatchSession initial = {});

    std::size_t count() const;
    unsigned allowance() const {
        return allowance_;
    }

    // Return a snapshot, including completed matches.
    std::optional<MatchSession> get(const std::string& id) const;

    // Apply an edit atomically. Exceptions leave the stored match intact.
    // The edit runs under the store lock and must not call back into the store.
    bool update(const std::string& id, const std::function<void(MatchSession&)>& edit);

private:
    const unsigned allowance_;
    mutable std::mutex mutex_;
    std::unordered_map<std::string, MatchSession> matches_;
};

} // namespace pretahovana::mock_server
