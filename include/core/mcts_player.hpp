#pragma once

#include <core/capture_gain_policy.hpp>
#include <core/mcts_search.hpp>
#include <core/uniform_random_policy.hpp>

namespace pretahovana {

// Each move starts a fresh, reproducible search using the configured seed.
template<class Geometry = CompetitionGeometry>
class MctsPlayer final : public IPlayer<Geometry> {
public:
    explicit MctsPlayer(MctsOptions options,
                        std::uint64_t node_limit = std::numeric_limits<std::uint64_t>::max())
        : options_(options), node_limit_(node_limit) {
        options_.validate();
    }

    SearchResult choose_move(const Board<Geometry>& board, Side side, SearchLimits limits) override {
        using Clock = std::chrono::steady_clock;
        const auto start = Clock::now();
        limits.node_limit = std::min(limits.node_limit, node_limit_);
        limits.reserve_return_time(start);

        std::mt19937 rng(options_.seed);
        const auto search = [&](auto policy) { return run_mcts_search(board, side, options_, limits, rng, policy); };
        const auto root = options_.rollout == RolloutStrategy::capture_gain
            ? search(CaptureGainPolicy{rng}) : search(UniformRandomPolicy{rng});
        SearchResult result;
        result.move = root.move;
        result.nodes_visited = root.tree_nodes;
        result.mcts = MctsSearchStatistics{root.completed_simulations, root.tree_nodes, root.max_depth,
                                           {root.visits.begin(), root.visits.end()}};
        result.elapsed = Clock::now() - start;
        return result;
    }

private:
    MctsOptions options_;
    std::uint64_t node_limit_;
};

} // namespace pretahovana
