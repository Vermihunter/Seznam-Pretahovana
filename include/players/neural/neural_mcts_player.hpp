#pragma once

#include <players/mcts_player_base.hpp>
#include <search/mcts/dirichlet_root_noise.hpp>
#include <search/mcts/neural_mcts_iteration.hpp>

namespace pretahovana {

template <class Geometry = CompetitionGeometry>
class NeuralMctsPlayer final : public MctsPlayerBase<Geometry> {
public:
    using Predictor = PolicyValuePredictor<Geometry>;

    NeuralMctsPlayer(const MctsOptions& options, std::shared_ptr<const Predictor> model,
                     std::uint64_t node_limit = std::numeric_limits<std::uint64_t>::max(),
                     DirichletRootNoise noise = {})
        : MctsPlayerBase<Geometry>(options, node_limit), noise_(noise), rng_(options.seed) {
        noise_.validate();
        set_predictor(std::move(model));
    }

    // Replacing a checkpoint invalidates all visits and predictions collected under its model ID.
    void set_predictor(std::shared_ptr<const Predictor> model) {
        if (!model)
            throw std::invalid_argument("A neural MCTS player needs a predictor");
        if (model_ && model_->model_id() != model->model_id())
            this->reset();
        model_ = std::move(model);
    }

private:
    MctsSearchResult<Geometry> search_tree(MctsTree<Geometry>& tree, const Board<Geometry>& board,
                                           Side side, const MctsOptions& options,
                                           SearchLimits limits) override {
        std::optional<std::array<double, Geometry::board_size>> root_priors;
        const auto simulate = [&](auto& nodes, auto& path, const auto& stop) {
            if (noise_.fraction > 0 && !root_priors) {
                auto& root = nodes.front();
                if (!detail::evaluate_neural_node(root, *model_, stop) || stop())
                    return MctsIterationResult::aborted;
                root_priors = noise_.mix(root.board, root.prediction->priors, rng_);
            }
            return run_neural_mcts_iteration(nodes, path, options.uct_exploration, *model_, stop,
                                             root_priors ? &*root_priors : nullptr);
        };
        return search_mcts_tree(tree, board, side, options, limits, std::chrono::steady_clock::now,
                                simulate);
    }

    std::shared_ptr<const Predictor> model_;
    DirichletRootNoise noise_;
    std::mt19937 rng_;
};

} // namespace pretahovana
