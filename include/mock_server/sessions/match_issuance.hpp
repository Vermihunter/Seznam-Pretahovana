#pragma once

#include <mock_server/sessions/game_session_store.hpp>
#include <mock_server/sessions/match_session.hpp>

namespace pretahovana::mock_server {

struct WaitForGames {
    std::vector<std::string> playing;
};
struct ActiveGameLimitReached {};
struct MatchClosed {
    protocol::Match match;
};
using NextGameResult =
    std::variant<protocol::Next, WaitForGames, ActiveGameLimitReached, MatchClosed>;

protocol::Match match_state(const std::string& id, const MatchSession& match);

// Call inside a match-store update so requests cannot claim the same pair slot.
NextGameResult issue_next_game(const std::string& id, MatchSession& match, GameSessionStore& games,
                               const std::string& opponent, MoveTiming timing);

} // namespace pretahovana::mock_server
