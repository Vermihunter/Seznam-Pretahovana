#pragma once

#include <neural/inference/policy_value_prediction.hpp>
#include <search/mcts/mcts_position.hpp>
#include <search/mcts/mcts_reward.hpp>

#include <functional>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace pretahovana {

template <class Geometry = CompetitionGeometry>
class PolicyValuePredictor {
public:
    using Position = MctsPosition<Geometry>;
    using Prediction = PolicyValuePrediction<Geometry>;
    using ShouldStop = std::function<bool()>;

    virtual ~PolicyValuePredictor() = default;

    // Cache and tree entries can be reused only for the same model version.
    std::string_view model_id() const {
        return model_id_;
    }

    /**
     * Return legal move priors and a value in [-1, 1] for the player to move.
     * Terminal positions have zero priors and their exact normalized stone margin.
     * Check cancellation before starting and after inference. An in-flight evaluation
     * finishes, but its result is discarded if cancellation was requested.
     * Malformed model outputs raise an exception.
     */
    std::optional<Prediction> predict(const Position& position,
                                      const ShouldStop& should_stop = {}) const {
        if (should_stop && should_stop())
            return std::nullopt;
        if (position.board.is_terminal()) {
            return Prediction{.value =
                                  NormalizedStoneMarginReward{}(position.board, position.to_move)};
        }
        auto prediction = predict_nonterminal(position);
        if (should_stop && should_stop())
            return std::nullopt;
        return prediction;
    }

    // Return side-to-move values in input order. On cancellation, return the completed prefix.
    // Backends with batch inference can evaluate several positions in one forward pass.
    virtual std::vector<double> predict_values(std::span<const Position> positions,
                                               const ShouldStop& should_stop = {}) const {
        std::vector<double> values;
        values.reserve(positions.size());
        for (const auto& position : positions) {
            const auto prediction = predict(position, should_stop);
            if (!prediction)
                break;
            values.push_back(prediction->value);
        }
        return values;
    }

protected:
    // Supply a new identity whenever the frozen model's weights or architecture change.
    explicit PolicyValuePredictor(std::string model_id) : model_id_(std::move(model_id)) {
        if (model_id_.empty())
            throw std::invalid_argument("A policy/value model needs a nonempty ID");
    }

private:
    virtual Prediction predict_nonterminal(const Position& position) const = 0;
    const std::string model_id_;
};

} // namespace pretahovana
