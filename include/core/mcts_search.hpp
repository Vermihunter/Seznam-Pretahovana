#pragma once

#include <core/mcts_iteration.hpp>
#include <core/mcts_options.hpp>
#include <core/mcts_root_result.hpp>
#include <algorithm>
#include <bit>

namespace pretahovana {

template<class Geometry>
struct MctsSearchResult : MctsRootResult<Geometry> {
    std::uint64_t completed_simulations{};
    int max_depth{};
};

/**
 * @brief Search one position and return the most visited legal move.
 * @param limits Absolute deadline and maximum tree size, including the root.
 *        An iteration adds at most one node. Its rollout can finish in the last slot.
 * @param rng Generator for expansion, which the rollout policy may also share.
 * @param move_pick Policy for choosing moves during a rollout.
 * @param now Steady-clock time source, replaceable for deterministic deadline tests.
 * @return Completed root visits, with the lowest legal move as a fallback until a visit completes.
 */
template<class Geometry, class MovePickPolicy, class Now = decltype(&std::chrono::steady_clock::now)>
MctsSearchResult<Geometry> run_mcts_search(const Board<Geometry>& board, Side side, const MctsOptions& options,
                                           SearchLimits limits, std::mt19937& rng, MovePickPolicy&& move_pick,
                                           Now now = std::chrono::steady_clock::now) {
    const auto budget = options.budget_for(limits);
    const auto fallback = unvisited_mcts_root(board);
    if (!fallback.move || limits.node_limit == 0) return {fallback};

    std::vector<MctsNode<Geometry>> tree{{0, board, side}};
    const auto deadline_reached = [&] { return now() >= limits.deadline; };
    int max_depth = 0;
    while (budget.can_start_simulation(tree.front().visits, tree.size(), now())) {
        const auto iteration = run_mcts_iteration(tree, 0, options.uct_exploration, rng, move_pick, deadline_reached);
        // Expansion appends one node. Each new occupied hole is one ply from the root.
        const auto added_stones = tree.back().board.occupancy() & ~board.occupancy();
        max_depth = std::max(max_depth, std::popcount(added_stones));
        if (iteration == MctsIterationResult::aborted) break;
    }

    return {mcts_root_result(tree, 0), tree.front().visits, max_depth};
}

} // namespace pretahovana
