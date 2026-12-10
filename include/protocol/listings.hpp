#pragma once

#include <protocol/match.hpp>

namespace pretahovana::protocol {

struct GameSummary {
    std::string id;
    int level;
    Side you_are;
    GameStatus status;
    int ply;
    Stones stones;
    std::string created_at;
    std::optional<MatchReference> match;
};

struct GamePage {
    std::vector<GameSummary> games;
    std::optional<std::string> next;
};

struct MatchList {
    std::vector<Match> matches;
    int max_matches;
};

} // namespace pretahovana::protocol
