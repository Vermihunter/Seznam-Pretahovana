#pragma once

#include <http/client.hpp>
#include <string_view>

namespace pretahovana::train {

struct Options {
    http::ClientConfig client;
    protocol::CreateGameRequest request{1};
    int games = 1;
    std::string player = "greedy";
};

constexpr std::string_view usage =
    "train [--url URL] [--level 1..13] [--side first|second|random] "
    "[--games N] [--player greedy|random] [--concurrency 1..20]";

Options parse_options(int argc, char** argv);

} // namespace pretahovana::train
