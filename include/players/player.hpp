#pragma once

#include <core/board/board.hpp>
#include <search/mcts/mcts_search_statistics.hpp>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>

namespace pretahovana {

namespace llm {
struct MoveDecision;
}

/// Time and node budgets for a single move decision.
struct SearchLimits {
    /// Absolute stop time. The default allows an untimed local search.
    std::chrono::steady_clock::time_point deadline = std::chrono::steady_clock::time_point::max();
    /// Alpha-beta counts node entries. MCTS counts nodes stored in the tree. Both include the root.
    std::uint64_t node_limit = std::numeric_limits<std::uint64_t>::max();
    /// Leave time to return the selected move before the hard deadline.
    void reserve_return_time(std::chrono::steady_clock::time_point now) {
        using Clock = std::chrono::steady_clock;
        if (deadline > now && deadline != Clock::time_point::max()) {
            const Clock::duration reserve = std::chrono::milliseconds(1);
            deadline -= std::min(reserve, (deadline - now) / 10);
        }
    }
};

/// The selected move and measurements from the search that produced it.
struct SearchResult {
    std::optional<Move> move; ///< Empty if the board has no legal moves.
    std::uint64_t nodes_visited{};
    std::chrono::steady_clock::duration elapsed{};
    std::uint64_t cutoffs{};
    int completed_depth{};
    std::optional<int> exact_score{}; ///< Final stone margin for the side to move when solved.
    std::optional<MctsSearchStatistics> mcts;     ///< Populated only by an MCTS search.
    std::shared_ptr<const llm::MoveDecision> llm; ///< Only LLM players allocate turn telemetry.
    std::optional<bool> forced_win;               ///< Completed endgame proof for the side to move.
};

/// A move selector that may retain search state between turns of one game.
template <class Geometry = CompetitionGeometry>
class IPlayer {
public:
    virtual ~IPlayer() = default;

    /// Drop game-specific search state before a new game or after the evaluator changes.
    virtual void reset() {}

    /// Choose a legal move for side within the search limits, leaving board unchanged.
    virtual SearchResult choose_move(const Board<Geometry>& board, Side side,
                                     SearchLimits limits) = 0;
};

} // namespace pretahovana
