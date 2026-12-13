#pragma once

#include <evaluation/weighted_evaluator.hpp>

#include <bit>

namespace pretahovana {

// Select weights for each evaluated position, including positions below the search root.
template <class Geometry = CompetitionGeometry>
class PhaseEvaluator final : public IEvaluator<Geometry> {
public:
    PhaseEvaluator() = default;
    PhaseEvaluator(const EvaluationWeights& opening, const EvaluationWeights& midgame,
                   const EvaluationWeights& endgame)
        : opening_(opening), midgame_(midgame), endgame_(endgame) {}

    bool supports_periodic_deadline_checks() const override {
        return true;
    }

    EvaluationBreakdown breakdown(const Board<Geometry>& board, Side side) const {
        return evaluator_for(board).breakdown(board, side);
    }

private:
    // Opening above 2/3 empty, midgame above 1/3 empty, then endgame.
    const WeightedEvaluator<Geometry>& evaluator_for(const Board<Geometry>& board) const {
        const int empty = std::popcount(board.legal_moves());
        if (3 * empty > 2 * Geometry::board_size)
            return opening_;
        if (3 * empty > Geometry::board_size)
            return midgame_;
        return endgame_;
    }

    int estimate_for_first(const Board<Geometry>& board) const override {
        return evaluator_for(board).evaluate(board, Side::first);
    }

    WeightedEvaluator<Geometry> opening_, midgame_, endgame_;
};

} // namespace pretahovana
