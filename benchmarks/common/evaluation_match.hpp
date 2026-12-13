#pragma once

#include <tournament/reporting/tournament_statistics.hpp>

#include <nlohmann/json.hpp>

#include <array>
#include <chrono>
#include <stdexcept>
#include <string>
#include <vector>

namespace pretahovana::benchmark {

struct MatchOpening {
    unsigned seed;
    Board<> board;
    Side side;
};

inline std::array<GameResult<CompetitionGeometry>, 2>
play_opening_pair(const MatchOpening& opening, IPlayer<>& candidate, IPlayer<>& baseline,
                  std::chrono::milliseconds move_budget) {
    const auto play = [&](IPlayer<>& first, IPlayer<>& second) {
        auto game = run_game(first, second, opening.board, opening.side, move_budget);
        if (game.illegal_move_by)
            throw std::runtime_error("Illegal benchmark move at seed " +
                                     std::to_string(opening.seed));
        return game;
    };
    return {play(candidate, baseline), play(baseline, candidate)};
}

inline TournamentStatistics play_pairs(IPlayer<>& candidate, IPlayer<>& baseline,
                                       const std::vector<MatchOpening>& openings,
                                       std::chrono::milliseconds move_budget) {
    std::vector<GameResult<CompetitionGeometry>> games;
    games.reserve(2 * openings.size());
    for (const auto& opening : openings) {
        for (auto& game : play_opening_pair(opening, candidate, baseline, move_budget))
            games.push_back(std::move(game));
    }
    return summarize_tournament(games);
}

inline nlohmann::json score_report(const TournamentScore& score, std::size_t games) {
    return {{"mean_stones", static_cast<double>(score.stones) / games},
            {"wins", score.wins},
            {"timeouts", score.timeouts}};
}

inline nlohmann::json player_report(const PlayerStatistics& stats, std::size_t pairs) {
    auto result = score_report(stats.total(), 2 * pairs);
    result["as_first"] = score_report(stats.as_first, pairs);
    result["as_second"] = score_report(stats.as_second, pairs);
    return result;
}

inline double mean_margin(const TournamentStatistics& stats, std::size_t pairs,
                          int candidate_timeout_penalty = 0) {
    const auto candidate = stats.a.total();
    const double difference = static_cast<double>(candidate.stones) - stats.b.total().stones;
    const double penalty = static_cast<double>(candidate_timeout_penalty) * candidate.timeouts;
    return (difference - penalty) / (2 * pairs);
}

} // namespace pretahovana::benchmark
