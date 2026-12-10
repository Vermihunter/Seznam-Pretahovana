#pragma once

#include <protocol/match.hpp>

#include <optional>
#include <string>
#include <vector>

namespace pretahovana::protocol {

// Returns an API error code, its explanation, and any recovery details.
struct Error {
    std::string error;
    std::string message;

    // Game errors can supply the current position or available moves.
    std::optional<Game> game;
    std::optional<std::vector<int>> legal_moves;

    // Match errors can identify pending games or supply the current match.
    std::optional<std::vector<std::string>> playing; // Game IDs for wait_for_games.
    std::optional<Match> match;
};

} // namespace pretahovana::protocol
