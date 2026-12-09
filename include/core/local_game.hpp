#pragma once

#include <core/player.hpp>

#include <chrono>
#include <vector>

namespace pretahovana {

template<class Geometry>
struct TurnRecord {
    Side mover;
    Move move;
    Bitboard flipped;
    Board<Geometry> board_after;
    std::chrono::steady_clock::duration thinking_time;
};

template<class Geometry>
struct GameResult {
    Board<Geometry> board;
    // Set only when a player returned an illegal move or omitted a required move.
    std::optional<Side> illegal_move_by;
    Board<Geometry> initial_board;
    // Accepted moves in play order, starting at initial_board.
    std::vector<TurnRecord<Geometry>> history;
};

// Play from the supplied position. Ownership and scores always use absolute sides.
template<class Geometry = CompetitionGeometry>
GameResult<Geometry> run_game(IPlayer<Geometry>& first, IPlayer<Geometry>& second,
                              Board<Geometry> board = {}, Side to_move = Side::first) {
    using Clock = std::chrono::steady_clock;
    GameResult<Geometry> game{board, std::nullopt, board, {}};
    while (!game.board.is_terminal()) {
        auto& player = to_move == Side::first ? first : second;
        const auto start = Clock::now();
        const auto choice = player.choose_move(game.board, to_move, {});
        const auto elapsed = Clock::now() - start;

        const auto before = game.board;
        const auto next = choice.move ? game.board.play(to_move, *choice.move) : std::nullopt;
        if (!next) {
            game.illegal_move_by = to_move;
            break;
        }
        // Only previously occupied holes that changed owner were flipped.
        const Bitboard flipped = before.occupancy() & (before.first_stones() ^ game.board.first_stones());
        game.history.push_back({to_move, *choice.move, flipped, game.board, elapsed});
        to_move = *next;
    }
    return game;
}

} // namespace pretahovana
