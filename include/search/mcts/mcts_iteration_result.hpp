#pragma once

#include <search/mcts/mcts_backpropagation.hpp>

namespace pretahovana {

// Only completed iterations contribute visits and rewards.
enum class MctsIterationResult { completed, aborted };

// Commit one evaluated path, starting with the reward for the leaf's side to move.
template <class Geometry>
MctsIterationResult complete_mcts_iteration(MctsNodePool<Geometry>& tree,
                                            std::span<const MctsNodeId> path, double leaf_value) {
    backpropagate(tree, path, leaf_value);
    return MctsIterationResult::completed;
}

} // namespace pretahovana
