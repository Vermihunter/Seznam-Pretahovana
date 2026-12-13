#pragma once

#include <tournament/local_game.hpp>
#include <core/game/opening.hpp>

#include <cstddef>
#include <stdexcept>

namespace pretahovana {

// Play each opening twice. In each returned pair, a plays first, then b plays first.
// The first pair uses opening_seed; subsequent pairs use consecutive seeds.
template<class Geometry = CompetitionGeometry>
std::vector<GameResult<Geometry>> run_paired_tournament(
    IPlayer<Geometry>& a, IPlayer<Geometry>& b, std::size_t game_count,
    std::uint32_t opening_seed,
    std::optional<std::chrono::steady_clock::duration> move_budget = std::nullopt) {
    if (game_count % 2 != 0) {
        throw std::invalid_argument("Paired tournaments require an even game count");
    }

    std::vector<GameResult<Geometry>> games;
    games.reserve(game_count);
    for (std::size_t pair = 0; pair < game_count / 2; ++pair) {
        const auto opening = generate_opening<Geometry>(opening_seed++);
        games.push_back(run_game(a, b, opening.board, Side::first, move_budget));
        games.push_back(run_game(b, a, opening.board, Side::first, move_budget));
    }
    return games;
}

} // namespace pretahovana
