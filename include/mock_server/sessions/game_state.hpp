#pragma once

#include <mock_server/sessions/game_session_store.hpp>

namespace pretahovana::mock_server {

// Build the common response, optionally including GET-only history and timing fields.
protocol::Game game_state(const std::string& id, const GameSession& session, bool include_details);

} // namespace pretahovana::mock_server
