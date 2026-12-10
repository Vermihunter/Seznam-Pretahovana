#pragma once

#include <mock_server/game_session_store.hpp>

namespace pretahovana::mock_server {

GameSession start_game(protocol::CreateGameRequest request, const std::string& opponent);

enum class TurnResult { accepted, finished, stale, illegal };

// Validate and apply a client move and, if space remains, the opponent's reply.
TurnResult submit_turn(GameSession& game, protocol::MoveRequest request, const std::string& opponent,
                       std::chrono::steady_clock::time_point received);

} // namespace pretahovana::mock_server
