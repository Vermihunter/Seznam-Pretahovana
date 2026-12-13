#pragma once

#include <core/board/board.hpp>

#include <concepts>
#include <stdexcept>

namespace pretahovana {

// Both comparisons must hold, so NaN and infinities are rejected as well.
constexpr bool is_valid_mcts_reward(double value) {
    return value >= -1.0 && value <= 1.0;
}

// Score a finished board from the supplied side's perspective in [-1, 1].
template <class Policy, class Geometry>
concept TerminalRewardPolicy = requires(Policy& policy, const Board<Geometry>& board, Side side) {
    { policy(board, side) } -> std::convertible_to<double>;
};

/**
 * @brief Convert a final stone margin to an MCTS value in [-1, 1].
 * @param final_margin Stones owned by the evaluated side minus its opponent's stones.
 * @return The margin divided by the geometry's cell count. Positive values favor the evaluated side.
 *         Leaf evaluations use the leaf's side to move, including when the leaf is already terminal.
 * @throws std::invalid_argument If the margin exceeds the board's capacity in either direction.
 */
template <class Geometry>
constexpr double mcts_reward(int final_margin) {
    constexpr int cells = Geometry::board_size;
    static_assert(cells > 0);
    if (final_margin < -cells || final_margin > cells) {
        throw std::invalid_argument("Final stone margin exceeds the board size");
    }
    return static_cast<double>(final_margin) / cells;
}

// Classical MCTS rewards the final stone margin as a fraction of all playable cells.
struct NormalizedStoneMarginReward {
    template <class Geometry>
    constexpr double operator()(const Board<Geometry>& board, Side side) const {
        return mcts_reward<Geometry>(board.score(side));
    }
};

} // namespace pretahovana
