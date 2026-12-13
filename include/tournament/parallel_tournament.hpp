#pragma once

#include <tournament/tournament.hpp>

#include <algorithm>
#include <future>
#include <utility>

namespace pretahovana {

// Run independent opening pairs concurrently and preserve pair and seat order in the result.
template <class Geometry = CompetitionGeometry, class PlayPair>
std::vector<GameResult<Geometry>> run_parallel_pairs(std::size_t game_count,
                                                     std::size_t max_workers, PlayPair play_pair) {
    if (max_workers == 0 || game_count % 2 != 0) {
        throw std::invalid_argument("Parallel tournaments require workers and an even game count");
    }

    const auto pairs = game_count / 2;
    const auto workers = std::min(max_workers, pairs);
    std::vector<GameResult<Geometry>> games(game_count);
    std::vector<std::future<void>> tasks;
    for (std::size_t worker = 0; worker < workers; ++worker) {
        tasks.push_back(std::async(std::launch::async, [=, &games] {
            for (auto pair = worker; pair < pairs; pair += workers) {
                auto results = play_pair(pair);
                games[2 * pair] = std::move(results[0]);
                games[2 * pair + 1] = std::move(results[1]);
            }
        }));
    }
    for (auto& task : tasks) {
        task.get();
    }
    return games;
}

// Each factory returns a fresh player for the supplied pair seed.
template <class Geometry = CompetitionGeometry, class MakeA, class MakeB>
std::vector<GameResult<Geometry>> run_parallel_tournament(
    MakeA make_a, MakeB make_b, std::size_t game_count, std::uint32_t opening_seed,
    std::size_t max_workers,
    std::optional<std::chrono::steady_clock::duration> move_budget = std::nullopt) {
    return run_parallel_pairs<Geometry>(game_count, max_workers, [=](std::size_t pair) {
        const auto seed = opening_seed + static_cast<std::uint32_t>(pair);
        auto a = make_a(seed);
        auto b = make_b(seed);
        return run_paired_tournament<Geometry>(a, b, 2, seed, move_budget);
    });
}

} // namespace pretahovana
