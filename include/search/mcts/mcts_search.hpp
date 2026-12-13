#pragma once

#include <search/mcts/mcts_iteration.hpp>
#include <search/mcts/mcts_options.hpp>
#include <search/mcts/mcts_root_result.hpp>
#include <search/mcts/mcts_tree.hpp>
#include <algorithm>
#include <bit>

namespace pretahovana {

// Report new simulations separately from the visits inherited at the root.
template<class Geometry>
struct MctsSearchResult : MctsRootResult<Geometry> {
    std::uint64_t completed_simulations{};
    int max_depth{};
    std::size_t reused_nodes{};
    std::array<std::uint64_t, Geometry::board_size> previous_visits{}; // By root move before this search.
};

// Snapshot child visits before either strategy starts adding new simulations.
template<class Geometry>
auto retained_root_visits(const MctsNodePool<Geometry>& nodes) {
    std::array<std::uint64_t, Geometry::board_size> visits{};
    for (const auto id : nodes.front().children) {
        const auto& child = nodes[id];
        visits[child.incoming_move->hole] = child.visits;
    }
    return visits;
}

// Drive either search strategy with the same retained tree, deadlines and visit accounting.
template<class Geometry, class Now, class Simulate>
MctsSearchResult<Geometry> search_mcts_tree(MctsTree<Geometry>& tree, Board<Geometry> board, Side side,
                                            const MctsOptions& options, SearchLimits limits, Now now, Simulate simulate) {
    const auto budget = options.budget_for(limits);
    const auto fallback = unvisited_mcts_root(board);
    // Tree preparation and simulations share one absolute deadline.
    const auto deadline_reached = [&] { return now() >= limits.deadline; };
    const auto reused_nodes = tree.prepare(board, side, limits.node_limit, deadline_reached);
    auto& nodes = tree.nodes;

    if (nodes.empty()) {
        return {fallback};
    }

    const auto previous_visits = retained_root_visits(nodes);

    std::vector<MctsNodeId> path;
    std::uint64_t completed = 0;
    while (budget.can_start_simulation(completed, nodes.size(), now())) {
        const auto iteration = simulate(nodes, path, deadline_reached);
        // Expansion appends one node. Each new occupied hole is one ply from the root.
        const auto added_stones = nodes.back().board.occupancy() & ~board.occupancy();
        tree.max_depth = std::max(tree.max_depth, std::popcount(added_stones));
        // An interrupted expansion consumes space but earns no visit.
        if (iteration == MctsIterationResult::aborted) {
            break;
        }

        ++completed;
    }

    return {mcts_root_result(nodes, 0), completed, tree.max_depth, reused_nodes, previous_visits};
}

/**
 * @brief Search one position and select a move using retained and newly completed visits.
 * @param tree Previous search tree for this game, or an empty tree for a fresh search.
 * @param board Root position copied into the search.
 * @param side Player to move at the root.
 * @param options Simulation cap and exploration settings.
 * @param limits Absolute deadline and maximum tree size, including the root.
 *        An iteration adds at most one node. Its rollout can finish in the last slot.
 * @param rng Generator for expansion, which the rollout policy may also share.
 * @param move_pick Policy for choosing moves during a rollout.
 * @param now Steady-clock time source, replaceable for deterministic deadline tests.
 * @param policies Strategies used throughout this search. Reset a retained tree when they change.
 * @return Completed root visits, with the lowest legal move as a fallback until a visit completes.
 */
template<class Geometry, class MovePickPolicy, class Now = decltype(&std::chrono::steady_clock::now)>
MctsSearchResult<Geometry> run_mcts_search(MctsTree<Geometry>& tree, Board<Geometry> board,
                                           Side side, const MctsOptions& options,
                                           SearchLimits limits, std::mt19937& rng, MovePickPolicy&& move_pick,
                                           Now now = std::chrono::steady_clock::now,
                                           const MctsPolicies<Geometry>& policies = {}) {
    // Classical simulations share the expansion RNG and caller-selected rollout policy.
    const auto simulate = [&](auto& nodes, auto& path, const auto& stop) {
        return run_mcts_iteration(nodes, 0, path, options.uct_exploration, rng, move_pick, stop,
                                  NormalizedStoneMarginReward{}, policies);
    };
    return search_mcts_tree(tree, board, side, options, limits, now, simulate);
}

// Standalone searches start with an empty tree.
template<class Geometry, class MovePickPolicy, class Now = decltype(&std::chrono::steady_clock::now)>
MctsSearchResult<Geometry> run_mcts_search(const Board<Geometry>& board, Side side, const MctsOptions& options,
                                           SearchLimits limits, std::mt19937& rng, MovePickPolicy&& move_pick,
                                           Now now = std::chrono::steady_clock::now,
                                           const MctsPolicies<Geometry>& policies = {}) {
    MctsTree<Geometry> tree;
    return run_mcts_search(tree, board, side, options, limits, rng, move_pick, now, policies);
}

} // namespace pretahovana
