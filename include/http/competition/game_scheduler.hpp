#pragma once

#include <http/client/client.hpp>
#include <http/competition/remote_game.hpp>
#include <players/player_factory.hpp>

#include <functional>
#include <stop_token>
#include <variant>
#include <vector>

namespace pretahovana::http {

/// Ask the scheduler to retry after an outstanding game finishes.
struct WaitForGameCompletion {};
using GameRequest = std::variant<std::optional<protocol::Game>, WaitForGameCompletion>;
using GameSource = std::function<GameRequest(Client&)>;
using GameFinished = std::function<void(const protocol::Game&, const SubmissionTiming&)>;

/// Each worker owns a player and requests a game when idle. Source calls are serialized, and
/// nullopt ends issuance. WaitForGameCompletion pauses requests until a worker finishes.
/// Completion callbacks are serialized. Results are returned in unspecified order.
/// On stop or failure, finish games already issued and join all workers.
std::vector<protocol::Game> run_remote_games(const ClientConfig& config, PlayerFactory make_player,
                                             GameSource next_game, std::stop_token stop = {},
                                             GameFinished on_finished = {});

} // namespace pretahovana::http
