#pragma once

#include <search/mcts/mcts_node.hpp>
#include <search/mcts/mcts_reward.hpp>

#include <optional>
#include <ranges>
#include <span>
#include <stdexcept>
#include <vector>

namespace pretahovana {

/**
 * @brief Add one completed simulation to the nodes on its selected path.
 * @param tree Node storage used during selection.
 * @param path Distinct node IDs in root-to-leaf order, including any newly expanded child.
 * @param leaf_value Normalized reward for the leaf's side to move. A canceled evaluation
 *        passes std::nullopt and leaves all statistics unchanged.
 */
template <class Geometry>
void backpropagate(MctsNodePool<Geometry>& tree, std::span<const MctsNodeId> path,
                   std::optional<double> leaf_value) {
    if (!leaf_value)
        return;
    if (!is_valid_mcts_reward(*leaf_value)) {
        throw std::invalid_argument("MCTS leaf value must be finite and in [-1, 1]");
    }

    // Check the whole path before changing statistics.
    for (MctsNodeId id : path) {
        if (id >= tree.size())
            throw std::out_of_range("Unknown MCTS node in selected path");
    }

    double value = *leaf_value;
    for (MctsNodeId id : path | std::views::reverse) {
        auto& node = tree[id];
        ++node.visits;
        node.value_sum += value;
        value = -value; // The parent has the opposite side to move.
    }
}

} // namespace pretahovana
