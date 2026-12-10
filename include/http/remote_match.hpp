#pragma once

#include <http/game_scheduler.hpp>

namespace pretahovana::http {

struct MatchResult {
    protocol::Match match; // Final score and game list fetched after workers finish.
    int unissued_games() const { return match.games.total - match.games.issued; }
};

// Play a newly created competition match using the server's pairing and issuance window.
MatchResult run_remote_match(const ClientConfig& config, const std::string& match_id,
                             PlayerFactory make_player);

} // namespace pretahovana::http
