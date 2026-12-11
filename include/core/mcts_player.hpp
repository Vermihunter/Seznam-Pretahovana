#pragma once

#include <core/alpha_beta_player.hpp>
#include <core/capture_gain_policy.hpp>
#include <core/mcts_search.hpp>
#include <core/uniform_random_policy.hpp>

namespace pretahovana {

// One game-local tree per player. Each turn uses a reproducible stream of new simulations.
template<class Geometry = CompetitionGeometry>
class MctsPlayer final : public IPlayer<Geometry> {
public:
    explicit MctsPlayer(MctsOptions options,
                        std::uint64_t node_limit = std::numeric_limits<std::uint64_t>::max())
        : options_(options), node_limit_(node_limit) {
        options_.validate();
    }

    void reset() override { tree_ = {}; }

    // Statistics collected under the old evaluator cannot guide the new one.
    void set_policies(MctsPolicies<Geometry> policies) {
        reset();
        policies_ = std::move(policies);
    }

    // Includes visits retained from earlier turns. Empty until a root child has a visit.
    std::optional<std::array<double, Geometry::board_size>> root_visit_distribution() const {
        if (tree_.nodes.empty()) return std::nullopt;
        return mcts_root_result(tree_.nodes, 0).visit_distribution();
    }

    SearchResult choose_move(const Board<Geometry>& board, Side side, SearchLimits limits) override {
        using Clock = std::chrono::steady_clock;
        const auto start = Clock::now();
        limits.node_limit = std::min(limits.node_limit, node_limit_);
        if (options_.endgame_empties > 0 && std::popcount(board.legal_moves()) <= options_.endgame_empties) {
            if (!tree_.nodes.empty()) reset();
            auto result = solve_endgame(board, side, limits);
            result.elapsed = Clock::now() - start;
            return result;
        }
        limits.reserve_return_time(start);

        std::mt19937 rng(options_.seed);
        const auto search = [&](auto policy) {
            return run_mcts_search(tree_, board, side, options_, limits, rng, policy, Clock::now, policies_);
        };
        const auto root = options_.rollout == RolloutStrategy::capture_gain
            ? search(CaptureGainPolicy{rng}) : search(UniformRandomPolicy{rng});
        SearchResult result;
        result.move = root.move;
        result.nodes_visited = root.tree_nodes;
        result.mcts = MctsSearchStatistics{root.completed_simulations, root.tree_nodes, root.max_depth,
                                           {root.visits.begin(), root.visits.end()}, root.reused_nodes};
        auto& visits = result.mcts->root_visits;
        for (std::size_t hole = 0; hole < visits.size(); ++hole) {
            if (visits[hole]) *visits[hole] -= root.previous_visits[hole];
        }
        result.elapsed = Clock::now() - start;
        return result;
    }

private:
    // The solver owns this turn's budget. An interrupted solve can still return a legal move.
    SearchResult solve_endgame(const Board<Geometry>& board, Side side, SearchLimits limits) const {
        AlphaBetaPlayer<Geometry> solver({.endgame_empties = options_.endgame_empties});
        auto result = solver.choose_move(board, side, limits);
        auto& stats = result.mcts.emplace();
        const auto root = unvisited_mcts_root(board);
        stats.root_visits.assign(root.visits.begin(), root.visits.end());
        auto& endgame = stats.endgame.emplace();
        endgame.nodes_visited = result.nodes_visited;
        endgame.completed_depth = result.completed_depth;
        if (result.exact_score) endgame.exact_reward = mcts_reward<Geometry>(*result.exact_score);
        return result;
    }

    MctsOptions options_;
    MctsPolicies<Geometry> policies_;
    std::uint64_t node_limit_;
    MctsTree<Geometry> tree_;
};

} // namespace pretahovana
