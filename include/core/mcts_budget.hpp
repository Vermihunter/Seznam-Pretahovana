#pragma once

#include <core/player.hpp>

namespace pretahovana {

// Limits for one move. Tree nodes and completed simulations are counted independently.
struct MctsBudget {
    SearchLimits limits;
    std::uint64_t simulation_limit;

    // A new iteration may start only while all three budgets have room.
    bool can_start_simulation(std::uint64_t completed_simulations, std::uint64_t nodes_visited,
                              std::chrono::steady_clock::time_point now) const {
        return completed_simulations < simulation_limit &&
               nodes_visited < limits.node_limit && now < limits.deadline;
    }
};

} // namespace pretahovana
