#pragma once

#include <evaluation/leaf_evaluator.hpp>
#include <evaluation/score_perspective.hpp>

namespace pretahovana {

/// Convert handcrafted first-player estimates into side-relative leaf scores.
template <class Geometry = CompetitionGeometry>
class IEvaluator : public ILeafEvaluator<Geometry> {
public:
    /// Evaluators can be owned through the shared interface.
    virtual ~IEvaluator() = default;

    /// Estimate the final stone difference from the given side's perspective.
    /// Positive favors that side, zero is even, and one point is one stone of margin.
    int evaluate(const Board<Geometry>& board, Side side) const {
        // The final stone margin is exact and needs no estimate.
        if (board.is_terminal()) {
            return board.score(side);
        }

        const int estimate = estimate_for_first(board);
        return score_for_side(estimate, side);
    }

    /// Handcrafted estimates finish synchronously. Search checks its deadline around the evaluation.
    std::optional<int> evaluate_leaf(const Board<Geometry>& board, Side side,
                                     typename ILeafEvaluator<Geometry>::Deadline) const final {
        return evaluate(board, side);
    }

private:
    /// Called only on unfinished boards. Return first's estimated margin in
    /// [-Geometry::board_size, Geometry::board_size].
    virtual int estimate_for_first(const Board<Geometry>& board) const = 0;
};

} // namespace pretahovana
