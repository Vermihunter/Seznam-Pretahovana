#pragma once

#include <players/mcts_player_base.hpp>
#include <search/mcts/capture_gain_policy.hpp>
#include <search/mcts/uniform_random_policy.hpp>

namespace pretahovana {

template <class Geometry = CompetitionGeometry>
class MctsPlayer final : public MctsPlayerBase<Geometry> {
public:
    explicit MctsPlayer(const MctsOptions& options,
                        std::uint64_t node_limit = std::numeric_limits<std::uint64_t>::max())
        : MctsPlayerBase<Geometry>(options, node_limit) {}

    // Statistics collected under the old evaluator cannot guide the new one.
    void set_policies(MctsPolicies<Geometry> policies) {
        this->reset();
        policies_ = std::move(policies);
    }

private:
    MctsSearchResult<Geometry> search_tree(MctsTree<Geometry>& tree, const Board<Geometry>& board,
                                           Side side, const MctsOptions& options,
                                           SearchLimits limits) override {
        std::mt19937 rng(options.seed);
        const auto search = [&](auto policy) {
            return run_mcts_search(tree, board, side, options, limits, rng, policy,
                                   std::chrono::steady_clock::now, policies_);
        };
        return options.rollout == RolloutStrategy::capture_gain ? search(CaptureGainPolicy{rng})
                                                                : search(UniformRandomPolicy{rng});
    }

    MctsPolicies<Geometry> policies_;
};

} // namespace pretahovana
