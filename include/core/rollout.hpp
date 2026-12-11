#pragma once

#include <core/board.hpp>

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
 * @param should_stop Zero-argument cancellation callback of deduced type `ShouldStop`.
 *        Checked before each move and before scoring. Return true to cancel.
 *        For a deadline, pass `[&] { return std::chrono::steady_clock::now() >= limits.deadline; }`.
 *        For untimed play, pass `[] { return false; }`.
 * @return Final stone margin for `leaf_side`, or `std::nullopt` if canceled.
 * @throws std::logic_error If the policy chooses an illegal move.
 */
template<class Geometry, class MovePickPolicy, class ShouldStop>
std::optional<int> rollout(Board<Geometry> board, Side leaf_side, MovePickPolicy&& move_pick, ShouldStop&& should_stop) {
    Side to_move = leaf_side;
    while (!should_stop()) {
        if (board.is_terminal()) return board.score(leaf_side);
        const Move move = move_pick(std::as_const(board), to_move);
        const auto next = board.play(to_move, move);
        if (!next) throw std::logic_error("Rollout policy chose an illegal move");
        to_move = *next;
    }
    return std::nullopt;
}

} // namespace pretahovana
