#pragma once

#include <core/player.hpp>
#include <protocol/game.hpp>

namespace pretahovana::http {

class Client;

// Play from a server snapshot and return the final status and stone counts.
// A timeout reported by the game server is a terminal result.
protocol::Game run_remote_game(Client& client, IPlayer<>& player, protocol::Game game);

} // namespace pretahovana::http
