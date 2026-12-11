#pragma once

#include <core/player.hpp>
#include <http/client.hpp>
#include <http/remote_game.hpp>

#include <functional>
#include <memory>
#include <stop_token>
#include <vector>
#include <variant>

namespace pretahovana::http {

using PlayerFactory = std::function<std::unique_ptr<IPlayer<>>()>;
struct WaitForGameCompletion {};
using GameRequest = std::variant<std::optional<protocol::Game>, WaitForGameCompletion>;
using GameSource = std::function<GameRequest(Client&)>;
using GameFinished = std::function<void(const protocol::Game&, const SubmissionTiming&)>;

// Each worker requests a game when idle. Source calls are serialized, and
// nullopt ends issuance. WaitForGameCompletion pauses requests until a worker finishes.
// Completion callbacks are serialized. Results are returned in unspecified order.
// On stop or failure, finish games already issued and join all workers.
std::vector<protocol::Game> run_remote_games(const ClientConfig& config, PlayerFactory make_player,
                                             GameSource next_game, std::stop_token stop = {}, GameFinished on_finished = {});

} // namespace pretahovana::http
