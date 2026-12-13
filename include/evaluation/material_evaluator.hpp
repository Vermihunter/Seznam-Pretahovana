#pragma once

#include <evaluation/evaluator.hpp>

namespace pretahovana {

// Use the current stone difference as the estimate of the final margin.
template <class Geometry = CompetitionGeometry>
class MaterialEvaluator final : public IEvaluator<Geometry> {
public:
    bool supports_periodic_deadline_checks() const override {
        return true;
    }

private:
    int estimate_for_first(const Board<Geometry>& board) const override {
        return board.score(Side::first);
    }
};

} // namespace pretahovana
