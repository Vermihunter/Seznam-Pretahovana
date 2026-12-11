#pragma once

#include <core/mcts_node.hpp>

#include <algorithm>
#include <cmath>

namespace pretahovana {

// Score an action from its parent's perspective. An unvisited child has mean zero.
// Count an unvisited parent as one visit so its first choice can follow the prior.
template<class Geometry>
double puct_score(std::uint64_t parent_visits, const MctsNode<Geometry>& child,
                  double exploration_constant, double prior) {
    const double parent_scale = std::sqrt(std::max(1.0, static_cast<double>(parent_visits)));
    const double bonus = exploration_constant * prior * parent_scale / (1.0 + child.visits);
    return -child.mean_value() + bonus;
}

} // namespace pretahovana
