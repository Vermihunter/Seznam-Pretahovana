#pragma once

#include <cstdint>
#include <optional>

namespace pretahovana {

// Work done by the exact solver on an MCTS player's turn.
struct MctsEndgameStatistics {
    std::uint64_t nodes_visited{}; // Includes nodes from an interrupted iteration.
    int completed_depth{};
    std::optional<double>
        exact_reward; // Terminal margin from the mover's perspective, normalized to [-1, 1].
};

} // namespace pretahovana
