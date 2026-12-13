#pragma once

#include <mock_server/sessions/game_session_store.hpp>
#include <mock_server/sessions/match_session.hpp>

namespace pretahovana::mock_server {

// Recompute the score from issued games and return their detail records in pair order.
std::vector<protocol::MatchGame> refresh_match_score(MatchSession& match, GameSessionStore& games,
                                                     std::chrono::steady_clock::time_point now);

} // namespace pretahovana::mock_server
