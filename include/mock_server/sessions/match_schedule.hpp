#pragma once

#include <core/types.hpp>
#include <mock_server/sessions/match_session.hpp>

#include <functional>

namespace pretahovana::mock_server {

// Both games of a pair carry the same seed and opposite client sides.
struct ScheduledMatchGame {
    int pair;
    Side client_side;
    std::uint32_t opening_seed;
};

// Select a slot without consuming it. Record the game ID only after creation succeeds.
std::optional<ScheduledMatchGame>
next_match_game(const MatchSession& match,
                const std::function<bool(const std::string&)>& is_finished);

} // namespace pretahovana::mock_server
