#pragma once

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
        const auto root = run_mcts_search(board, side, options_, limits, rng, UniformRandomPolicy{rng});
        return {root.move, root.tree_nodes, Clock::now() - start};
    }

private:
    MctsOptions options_;
    std::uint64_t node_limit_;
};

} // namespace pretahovana
