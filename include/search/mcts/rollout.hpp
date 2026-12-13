#pragma once

#include <core/board/board.hpp>
#include <search/mcts/mcts_reward.hpp>

#include <concepts>
#include <optional>
#include <stdexcept>
#include <utility>

namespace pretahovana {

/**
 * @brief Play out a position using the supplied move policy.
 *
 * @param board Starting position, copied for the simulation.
 * @param leaf_side Player to move at the start of the rollout.
 * @param move_pick Callable that takes the current board and side and returns a legal move.
 *        A policy that evaluates candidates can also accept should_stop as a third argument
 *        and return std::nullopt when it cancels.
 * @param should_stop Zero-argument cancellation callback of deduced type `ShouldStop`.
 *        Checked before each move and before scoring. Return true to cancel.
 *        For a deadline, pass `[&] { return std::chrono::steady_clock::now() >= limits.deadline; }`.
 *        For untimed play, pass `[] { return false; }`.
 * @param reward Callable that scores the finished board for `leaf_side`. Defaults to normalized stone margin.
 * @return The policy's reward in [-1, 1], or `std::nullopt` if canceled.
 * @throws std::logic_error If the move is illegal or the reward is nonfinite or outside [-1, 1].
 */
template <class Geometry, class MovePickPolicy, class ShouldStop,
          TerminalRewardPolicy<Geometry> Reward = NormalizedStoneMarginReward>
std::optional<double> rollout(Board<Geometry> board, Side leaf_side, MovePickPolicy&& move_pick,
                              ShouldStop&& should_stop, Reward&& reward = {}) {
    Side to_move = leaf_side;
    while (!should_stop()) {
        if (board.is_terminal()) {
            const double value = reward(std::as_const(board), leaf_side);
            if (!is_valid_mcts_reward(value)) {
                throw std::logic_error("Rollout reward must be finite and in [-1, 1]");
            }
            return value;
        }
        Move move;
        if constexpr (std::invocable<MovePickPolicy&, const Board<Geometry>&, Side, ShouldStop&>) {
            const auto picked = move_pick(std::as_const(board), to_move, should_stop);
            if (!picked)
                return std::nullopt;
            move = *picked;
        } else {
            move = move_pick(std::as_const(board), to_move);
        }
        const auto next = board.play(to_move, move);
        if (!next)
            throw std::logic_error("Rollout policy chose an illegal move");
        to_move = *next;
    }
    return std::nullopt;
}

} // namespace pretahovana
