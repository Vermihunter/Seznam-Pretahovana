#pragma once

#include <mock_server/match_session.hpp>

#include <functional>
#include <mutex>
#include <unordered_map>

namespace pretahovana::mock_server {

class MatchSessionStore {
public:
    // Create a match and return its opaque ID.
    std::string create(MatchSession initial = {});

    // Return a snapshot, including completed matches.
    std::optional<MatchSession> get(const std::string& id) const;

    // Apply an edit atomically. Exceptions leave the stored match intact.
    // The edit runs under the store lock and must not call back into the store.
    bool update(const std::string& id, const std::function<void(MatchSession&)>& edit);

private:
    mutable std::mutex mutex_;
    std::unordered_map<std::string, MatchSession> matches_;
};

} // namespace pretahovana::mock_server
