#pragma once

#include <core/greedy_player.hpp>
#include <core/random_player.hpp>
#include <http/game_scheduler.hpp>

#include <charconv>
#include <string_view>

namespace pretahovana::cli {

inline int positive_integer(std::string_view option, std::string_view text, int max) {
    int value{};
    const auto end = text.data() + text.size();
    const auto [pos, error] = std::from_chars(text.data(), end, value);
    if (error != std::errc{} || pos != end || value < 1 || value > max) {
        throw std::invalid_argument("Invalid value for " + std::string(option));
    }
    return value;
}

// Both remote executables accept the same connection and player options.
inline bool parse_remote_option(std::string_view key, std::string_view value,
                                http::ClientConfig& client, std::string& player) {
    if (key == "--url") client.base_url = value;
    else if (key == "--concurrency") client.concurrency = positive_integer(key, value, 20);
    else if (key == "--player") {
        if (value != "greedy" && value != "random") throw std::invalid_argument("Expected --player greedy or random");
        player = value;
    } else {
        return false;
    }
    return true;
}

inline http::PlayerFactory player_factory(std::string_view player) {
    if (player == "random") return [] { return std::make_unique<RandomPlayer<>>(std::random_device{}()); };
    return [] { return std::make_unique<GreedyPlayer<>>(); };
}

} // namespace pretahovana::cli
