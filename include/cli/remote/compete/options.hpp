#pragma once

#include <cli/remote/remote_player_options.hpp>
#include <http/client/client.hpp>

#include <string_view>

namespace pretahovana::compete {

struct Options {
    http::ClientConfig client;
    std::optional<std::string> resume_id;
    std::filesystem::path checkpoint = "match.json";
    cli::RemotePlayerOptions player;
};

constexpr std::string_view usage =
    "compete start --confirm-start [--checkpoint FILE]\n"
    "compete resume MATCH_ID\n"
    "Both commands accept [--url URL] [--player greedy|random|alpha-beta|alpha-beta-vulnerability|alpha-beta-vulnerability-reuse|alpha-beta-proof|alpha-beta-score|mcts] "
    "[--mcts-config FILE] [--max-depth N] [--endgame-empties N] [--node-limit N] [--concurrency 1..20]";

Options parse_options(int argc, char** argv);

} // namespace pretahovana::compete
