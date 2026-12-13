#pragma once

#include <search/mcts/mcts_endgame_statistics.hpp>

#include <cstdint>
#include <optional>
#include <vector>

namespace pretahovana {

// Statistics for one call to choose_move, including work interrupted by the deadline.
struct MctsSearchStatistics {
    std::uint64_t completed_simulations{}; // Only simulations whose reward was backed up.
    std::uint64_t
        tree_nodes{}; // Allocated nodes, including the root and any interrupted expansion.
    int max_depth{};  // Deepest tree node in plies from this root. Excludes rollout moves.
    std::vector<std::optional<std::uint64_t>>
        root_visits;              // By hole: empty if illegal, zero if unvisited.
    std::uint64_t reused_nodes{}; // Nodes retained from the preceding turn, included in tree_nodes.
    std::optional<MctsEndgameStatistics> endgame{}; // Present when the solver handled the root.
};

} // namespace pretahovana
