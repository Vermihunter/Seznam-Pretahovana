#pragma once

#include <core/player.hpp>
#include <http/client.hpp>

#include <functional>
#include <memory>
#include <stop_token>
#include <vector>

namespace pretahovana::http {

using PlayerFactory = std::function<std::unique_ptr<IPlayer<>>()>;
using GameSource = std::function<std::optional<protocol::Game>(Client&)>;

// Each worker requests a game when idle. Source calls are serialized, and
// nullopt ends issuance for all workers. Results are returned in unspecified order.
// On stop or failure, finish games already issued and join all workers.
std::vector<protocol::Game> run_remote_games(const ClientConfig& config, PlayerFactory make_player,
                                             GameSource next_game, std::stop_token stop = {});

} // namespace pretahovana::http
