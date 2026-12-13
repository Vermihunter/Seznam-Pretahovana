#pragma once

#include <tournament/local_game.hpp>

#include <cstddef>
#include <cstdint>
#include <vector>

namespace pretahovana {

struct TournamentScore {
    std::uint64_t stones{};
    std::size_t wins{};
    std::size_t timeouts{};
};

struct PlayerStatistics {
    TournamentScore as_first;
    TournamentScore as_second;

    // Combine the results from both seats.
    TournamentScore total() const {
        return {as_first.stones + as_second.stones,
                as_first.wins + as_second.wins,
                as_first.timeouts + as_second.timeouts};
    }
};

struct TournamentStatistics {
    PlayerStatistics a;
    PlayerStatistics b;
};

// Summarize games in run_paired_tournament order: A starts even-indexed games.
template<class Geometry>
TournamentStatistics summarize_tournament(const std::vector<GameResult<Geometry>>& games) {
    TournamentStatistics stats{};
    for (std::size_t i = 0; i < games.size(); ++i) {
        const auto& game = games[i];
        const bool a_starts = i % 2 == 0;
        auto& first = a_starts ? stats.a.as_first : stats.b.as_first;
        auto& second = a_starts ? stats.b.as_second : stats.a.as_second;
        const int first_stones = game.awarded_stones(Side::first);
        const int second_stones = game.awarded_stones(Side::second);
        first.stones += first_stones;
        second.stones += second_stones;
        first.wins += first_stones > second_stones;
        second.wins += second_stones > first_stones;
        first.timeouts += game.timed_out_by == Side::first;
        second.timeouts += game.timed_out_by == Side::second;
    }
    return stats;
}

} // namespace pretahovana
