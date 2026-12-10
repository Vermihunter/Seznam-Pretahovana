#pragma once

#include <mock_server/game_session_store.hpp>
#include <mock_server/match_session.hpp>

namespace pretahovana::mock_server {

// Recompute the score from issued games and return IDs that are still playing.
std::vector<std::string> refresh_match_score(MatchSession& match, GameSessionStore& games,
                                              std::chrono::steady_clock::time_point now);

} // namespace pretahovana::mock_server
