#pragma once

#include <cli/remote/remote_player_options.hpp>
#include <http/client/client.hpp>

#include <optional>
#include <string_view>

namespace pretahovana::train {

struct Options {
    http::ClientConfig client;
    std::optional<int> level = 1; // Empty selects all training levels.
    protocol::RequestedSide side = protocol::RequestedSide::random;
    int games = 1;
    cli::RemotePlayerOptions player;

    protocol::CreateGameRequest request_for_game(int issued) const;
};

constexpr std::string_view usage =
    "train [--url URL] [--level 1..13|all] [--side first|second|random] "
    "[--games N] [--player greedy|random|alpha-beta|alpha-beta-vulnerability|alpha-beta-vulnerability-reuse|alpha-beta-proof|alpha-beta-score|mcts] "
    "[--mcts-config FILE] [--max-depth N] [--endgame-empties N] [--node-limit N] [--concurrency 1..20]";

Options parse_options(int argc, char** argv);

} // namespace pretahovana::train
