#pragma once

#include <core/board/board.hpp>

#include <cstdint>
#include <map>
#include <utility>

namespace pretahovana::mock_server {

struct GameSession;

// Combined results for training games played at one level and on one side.
struct LevelStatistics {
    unsigned games = 0;
    unsigned won = 0;
    unsigned lost = 0;
    unsigned lost_on_time = 0;
    unsigned playing = 0;

    unsigned total_stones = 0;
    unsigned your_moves = 0;
    unsigned timed_moves = 0;
    std::int64_t total_ms = 0;
    int max_ms = 0;

    void record(const GameSession& session);
};

struct TrainingStatistics {
    unsigned games = 0;
    unsigned max_games = 0;
    std::map<std::pair<int, Side>, LevelStatistics> levels;
};

} // namespace pretahovana::mock_server
