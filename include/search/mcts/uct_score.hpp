#pragma once

#include <search/mcts/mcts_node.hpp>

#include <cmath>
#include <limits>

namespace pretahovana {

// Score a child for its parent using the validated UCT exploration constant.
// Higher scores are preferred. Unvisited children get the first simulation.
template <class Geometry>
double uct_score(std::uint64_t parent_visits, const MctsNode<Geometry>& child,
                 double exploration_constant) {
    if (child.visits == 0)
        return std::numeric_limits<double>::infinity();

    const double parent_value = -child.mean_value();
    if (parent_visits <= 1 || exploration_constant == 0.0)
        return parent_value;

    const double exploration =
        std::sqrt(std::log(static_cast<double>(parent_visits)) / static_cast<double>(child.visits));
    return parent_value + exploration_constant * exploration;
}

} // namespace pretahovana
