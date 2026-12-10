#pragma once

#include <protocol/game.hpp>

namespace pretahovana::protocol {

// Training results for one level and starting side. Averages are null until available.
struct LevelStatistics {
    int level;
    Side you_are;
    int games, won, lost, lost_on_time, playing;
    int your_moves;
    std::optional<double> avg_stones, avg_ms;
    std::optional<int> max_ms;
};

// Account usage and allowances returned by GET /me.
struct Account {
    std::string name;
    int games, max_games;
    int matches, max_matches;
    std::vector<LevelStatistics> levels;
};

struct RuleHole {
    int hole, q, r;
    std::vector<int> neighbors;
};

// Published board layout, rule descriptions, levels and move timings.
struct Rules {
    std::vector<RuleHole> holes;
    std::string numbering, move, flip, end;
    int min_level, max_level, match_level;
    int opening_plies, move_limit_ms, move_grace_ms;
};

} // namespace pretahovana::protocol
