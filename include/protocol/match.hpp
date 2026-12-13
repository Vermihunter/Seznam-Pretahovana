#pragma once

#include <protocol/game.hpp>

#include <optional>
#include <string>
#include <vector>

namespace pretahovana::protocol {

enum class MatchStatus { playing, finished };

// Counts scheduled games and tracks how many have been issued and completed.
struct MatchGames {
    int total;
    int issued;
    int finished;
    int playing;
};

// Summarizes completed games played by the client on one side.
struct MatchSide {
    int games;
    int won;
    int lost_on_time;

    int stones;
    std::optional<double> avg_stones; // JSON null until a game on this side finishes.
};

// Describes one issued game in the match detail list.
struct MatchGame {
    int pair;
    std::string game;
    Side you_are;

    GameStatus status;
    std::optional<int> stones; // JSON null while playing, zero on timeout.
};

// Reports match progress and the client's score across both sides.
struct Match {
    std::string id;
    int level;
    int pairs;
    MatchStatus status;

    MatchGames games;

    MatchSide first;
    MatchSide second;
    int stones;

    std::string created_at;
    std::string closes_at;                  // Last time the server can issue another game.
    std::optional<std::string> finished_at; // Omitted while playing.

    std::optional<std::vector<MatchGame>> list; // Match detail endpoint only.
};

// Returns the next issued game together with the updated match score.
struct Next {
    std::optional<Game> game; // JSON null when the match is complete.
    Match match;
};

} // namespace pretahovana::protocol
