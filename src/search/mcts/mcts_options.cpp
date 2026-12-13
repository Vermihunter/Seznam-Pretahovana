#include <search/mcts/mcts_options.hpp>

#include <cmath>
#include <stdexcept>

namespace pretahovana {

void MctsOptions::validate() const {
    if (rollout != RolloutStrategy::uniform_random && rollout != RolloutStrategy::capture_gain) {
        throw std::invalid_argument("Unknown MCTS rollout strategy");
    }
    if (!std::isfinite(uct_exploration) || uct_exploration < 0) {
        throw std::invalid_argument("UCT exploration must be finite and nonnegative");
    }
    if (simulation_limit <= 0)
        throw std::invalid_argument("MCTS simulation limit must be positive");
    if (endgame_empties < 0)
        throw std::invalid_argument("Endgame threshold must be nonnegative");
}

MctsBudget MctsOptions::budget_for(SearchLimits limits) const {
    validate();
    return {limits, static_cast<std::uint64_t>(simulation_limit)};
}

} // namespace pretahovana
