#pragma once

#include <players/player.hpp>
#include <protocol/game.hpp>

namespace pretahovana::http {

class Client;

// Client-observed time from submitting a turn to resolving its outcome, including retries.
struct SubmissionTiming {
    std::uint64_t count{};
    std::chrono::microseconds total{};
};

// Play from a server snapshot and return the final status and stone counts.
// A timeout reported by the game server is a terminal result.
protocol::Game run_remote_game(Client& client, IPlayer<>& player, protocol::Game game,
                               SubmissionTiming* timing = nullptr);

} // namespace pretahovana::http
