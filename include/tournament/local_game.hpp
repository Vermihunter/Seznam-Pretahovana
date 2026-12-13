#pragma once

#include <players/player.hpp>

#include <algorithm>
#include <chrono>
#include <utility>
#include <vector>

namespace pretahovana {

template <class Geometry>
struct TurnRecord {
    Side mover;
    Move move;
    Bitboard flipped;
    Board<Geometry> board_after;
    std::chrono::steady_clock::duration thinking_time;
    std::optional<MctsSearchStatistics> mcts;
    std::shared_ptr<const llm::MoveDecision> llm;
};

template <class Geometry>
struct GameResult {
    Board<Geometry> board;
    // Set only when a player returned an illegal move or omitted a required move.
    std::optional<Side> illegal_move_by;
    Board<Geometry> initial_board;
    // Accepted moves in play order, starting at initial_board.
    std::vector<TurnRecord<Geometry>> history;
    std::optional<Side> timed_out_by;
    std::chrono::steady_clock::duration timeout_latency{}; // Includes the rejected late decision.
    std::shared_ptr<const llm::MoveDecision> timeout_llm{};

    // Return the stone count used for scoring, including a timeout forfeiture.
    int awarded_stones(Side side) const {
        return timed_out_by == side ? 0 : board.stone_count(side);
    }
};

// Play from the supplied position. Ownership and scores always use absolute sides.
template <class Geometry = CompetitionGeometry>
GameResult<Geometry>
run_game(IPlayer<Geometry>& first, IPlayer<Geometry>& second, Board<Geometry> board = {},
         Side to_move = Side::first,
         std::optional<std::chrono::steady_clock::duration> move_budget = std::nullopt) {
    using Clock = std::chrono::steady_clock;
    first.reset();
    second.reset();
    GameResult<Geometry> game{board, std::nullopt, board, {}, std::nullopt};
    while (!game.board.is_terminal()) {
        auto& player = to_move == Side::first ? first : second;
        const auto start = Clock::now();
        SearchLimits limits;
        if (move_budget) {
            const auto budget = std::max(*move_budget, Clock::duration::zero());
            if (start < Clock::time_point::max() - budget) {
                limits.deadline = start + budget;
            }
        }
        auto choice = player.choose_move(game.board, to_move, limits);
        const auto finish = Clock::now();
        if (move_budget && finish > limits.deadline) {
            game.timed_out_by = to_move;
            game.timeout_latency = finish - start;
            game.timeout_llm = std::move(choice.llm);
            break;
        }
        const auto elapsed = finish - start;

        const auto before = game.board;
        const auto next = choice.move ? game.board.play(to_move, *choice.move) : std::nullopt;
        if (!next) {
            game.illegal_move_by = to_move;
            break;
        }
        // Only previously occupied holes that changed owner were flipped.
        const Bitboard flipped =
            before.occupancy() & (before.first_stones() ^ game.board.first_stones());
        game.history.push_back({to_move, *choice.move, flipped, game.board, elapsed,
                                std::move(choice.mcts), std::move(choice.llm)});
        to_move = *next;
    }
    return game;
}

} // namespace pretahovana
