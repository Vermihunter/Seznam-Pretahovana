#pragma once

#include <core/player.hpp>

namespace pretahovana {

template<class Geometry>
struct GameResult {
    Board<Geometry> board;
    // Set only when a player returned an illegal move or omitted a required move.
    std::optional<Side> illegal_move_by;
};

// Play from the supplied position. Ownership and scores always use absolute sides.
template<class Geometry = CompetitionGeometry>
GameResult<Geometry> run_game(IPlayer<Geometry>& first, IPlayer<Geometry>& second,
                              Board<Geometry> board = {}, Side to_move = Side::first) {
    while (!board.is_terminal()) {
        auto& player = to_move == Side::first ? first : second;
        const auto result = player.choose_move(board, to_move, {});
        if (!result.move) {
            return {board, to_move};
        }
        const auto next = board.play(to_move, *result.move);
        if (!next) {
            return {board, to_move};
        }
        to_move = *next;
    }
    return {board, std::nullopt};
}

} // namespace pretahovana
