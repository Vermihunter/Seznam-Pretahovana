#pragma once

#include <search/mcts/mcts_expansion.hpp>
#include <search/mcts/mcts_iteration_result.hpp>
#include <search/mcts/mcts_selection.hpp>
#include <search/mcts/rollout.hpp>

namespace pretahovana {

/**
 * @brief Select a path, expand at most one child, evaluate its leaf, and back up the reward.
 * @param tree Search tree shared by successive iterations.
 * @param root ID of the position to search.
 * @param path Scratch space reused across simulations in one search.
 * @param exploration_constant Validated UCT exploration weight.
 * @param rng Generator for choosing an unexplored action.
 * @param move_pick Move policy for nonterminal rollout positions.
 * @param should_stop Cancellation callback, checked before expansion, during rollout, and before backup.
 * @param reward Terminal reward policy, evaluated from the leaf's side to move.
 * @param policies Optional selection, prior and nonterminal leaf evaluation policies.
 * @return Aborted iterations leave visit counts and rewards untouched. A newly expanded child
 *         remains in the tree with zero visits.
 */
template <class Geometry, class MovePickPolicy, class ShouldStop,
          TerminalRewardPolicy<Geometry> Reward = NormalizedStoneMarginReward>
MctsIterationResult run_mcts_iteration(MctsNodePool<Geometry>& tree, MctsNodeId root,
                                       std::vector<MctsNodeId>& path, double exploration_constant,
                                       std::mt19937& rng, MovePickPolicy&& move_pick,
                                       ShouldStop&& should_stop, Reward&& reward = {},
                                       const MctsPolicies<Geometry>& policies = {}) {
    if (should_stop()) {
        return MctsIterationResult::aborted;
    }

    select_mcts_path(tree, root, exploration_constant, path, policies);
    if (should_stop()) {
        return MctsIterationResult::aborted;
    }

    // Expand at most one node before the rollout.
    if (const auto child = expand_mcts_node(tree, path.back(), rng)) {
        path.push_back(*child);
    }

    const auto& leaf = tree[path.back()];
    const auto value = policies.evaluate_leaf(leaf, move_pick, should_stop, reward);
    // A canceled rollout leaves the expanded child available for a later visit.
    if (!value || should_stop()) {
        return MctsIterationResult::aborted;
    }

    return complete_mcts_iteration(tree, path, *value);
}

// A standalone iteration owns its path. A multi-iteration search supplies a reusable one.
template <class Geometry, class MovePickPolicy, class ShouldStop,
          TerminalRewardPolicy<Geometry> Reward = NormalizedStoneMarginReward>
MctsIterationResult
run_mcts_iteration(MctsNodePool<Geometry>& tree, MctsNodeId root, double exploration_constant,
                   std::mt19937& rng, MovePickPolicy&& move_pick, ShouldStop&& should_stop,
                   Reward&& reward = {}, const MctsPolicies<Geometry>& policies = {}) {
    std::vector<MctsNodeId> path;
    return run_mcts_iteration(tree, root, path, exploration_constant, rng, move_pick, should_stop,
                              reward, policies);
}

} // namespace pretahovana
