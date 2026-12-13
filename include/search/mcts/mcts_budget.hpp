#pragma once

#include <players/player.hpp>

namespace pretahovana {

// Limits for one move. Tree nodes and completed simulations are counted independently.
struct MctsBudget {
    SearchLimits limits;
    std::uint64_t simulation_limit;

    // A new iteration may start only while all three budgets have room.
    bool can_start_simulation(std::uint64_t completed_simulations, std::uint64_t tree_nodes,
                              std::chrono::steady_clock::time_point now) const {
        return completed_simulations < simulation_limit &&
               tree_nodes < limits.node_limit && now < limits.deadline;
    }
};

} // namespace pretahovana
