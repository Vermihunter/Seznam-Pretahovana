#pragma once

#include <search/mcts/mcts_budget.hpp>

namespace pretahovana {

enum class RolloutStrategy { uniform_random, capture_gain };

// Settings shared by searches made by one classical MCTS player.
struct MctsOptions {
    double uct_exploration{};        // Zero selects by mean reward alone among visited children.
    std::int64_t simulation_limit{}; // Maximum completed simulations per move.
    std::uint32_t seed{};
    RolloutStrategy rollout{};
    int endgame_empties{}; // Solve at the root with this many vacancies or fewer. Zero disables it.

    void validate() const;
    // Retain the caller's node limit and absolute deadline for this search.
    MctsBudget budget_for(SearchLimits limits) const;
};

} // namespace pretahovana
