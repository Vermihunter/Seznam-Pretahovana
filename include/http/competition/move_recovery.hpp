#pragma once

#include <core/types.hpp>
#include <protocol/game.hpp>

namespace pretahovana::http {
class Client;
class GameLog;

// Return the server's position after a move. An ambiguous reply permits one
// retry, and only after confirming that the original turn is still playable.
protocol::Game submit_turn(Client& client, const protocol::Game& game, Move move,
                           GameLog* log = nullptr);

} // namespace pretahovana::http
