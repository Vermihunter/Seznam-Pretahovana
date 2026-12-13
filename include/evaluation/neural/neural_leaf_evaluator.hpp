#pragma once

#include <evaluation/leaf_evaluator.hpp>
#include <neural/inference/policy_value_predictor.hpp>

#include <cmath>
#include <memory>

namespace pretahovana {

// Use as the evaluator of AlphaBetaPlayer. The checkpoint is fixed for the evaluator's lifetime.
template <class Geometry = CompetitionGeometry>
class NeuralLeafEvaluator final : public ILeafEvaluator<Geometry> {
public:
    explicit NeuralLeafEvaluator(std::shared_ptr<const PolicyValuePredictor<Geometry>> predictor)
        : predictor_(std::move(predictor)) {
        if (!predictor_)
            throw std::invalid_argument("A neural leaf evaluator needs a predictor");
    }

    // Round the mover's normalized prediction to the nearest stone (half stones away from zero).
    std::optional<int>
    evaluate_leaf(const Board<Geometry>& board, Side side,
                  typename ILeafEvaluator<Geometry>::Deadline deadline) const override {
        if (board.is_terminal())
            return board.score(side);
        using Clock = std::chrono::steady_clock;
        const auto expired = [deadline] {
            return deadline != Clock::time_point::max() && Clock::now() >= deadline;
        };
        if (expired())
            return std::nullopt;
        const MctsPosition<Geometry> position{board, side};
        try {
            const auto values = predictor_->predict_values({&position, 1}, expired);
            if (values.size() != 1 || !is_valid_mcts_reward(values.front()) || expired())
                return std::nullopt;
            return static_cast<int>(std::lround(values.front() * Geometry::board_size));
        } catch (const std::exception&) {
            // Search keeps the last completed depth when inference fails.
            return std::nullopt;
        }
    }

private:
    std::shared_ptr<const PolicyValuePredictor<Geometry>> predictor_;
};

} // namespace pretahovana
