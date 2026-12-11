#pragma once

#include <core/mcts_player_base.hpp>
#include <core/neural_mcts_iteration.hpp>

namespace pretahovana {

template<class Geometry = CompetitionGeometry>
class NeuralMctsPlayer final : public MctsPlayerBase<Geometry> {
public:
    using Predictor = PolicyValuePredictor<Geometry>;

    NeuralMctsPlayer(MctsOptions options, std::shared_ptr<const Predictor> model,
                     std::uint64_t node_limit = std::numeric_limits<std::uint64_t>::max())
        : MctsPlayerBase<Geometry>(options, node_limit) {
        set_predictor(std::move(model));
    }

    // Replacing a checkpoint invalidates all visits and predictions collected under its model ID.
    void set_predictor(std::shared_ptr<const Predictor> model) {
        if (!model) throw std::invalid_argument("A neural MCTS player needs a predictor");
        if (model_ && model_->model_id() != model->model_id()) this->reset();
        model_ = std::move(model);
    }

private:
    MctsSearchResult<Geometry> search_tree(MctsTree<Geometry>& tree, const Board<Geometry>& board, Side side,
                                          const MctsOptions& options, SearchLimits limits) override {
        const auto simulate = [&](auto& nodes, auto& path, const auto& stop) {
            return run_neural_mcts_iteration(nodes, path, options.uct_exploration, *model_, stop);
        };
        return search_mcts_tree(tree, board, side, options, limits, std::chrono::steady_clock::now, simulate);
    }

    std::shared_ptr<const Predictor> model_;
};

} // namespace pretahovana
