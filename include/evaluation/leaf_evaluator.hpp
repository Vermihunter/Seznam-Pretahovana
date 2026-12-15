#pragma once

#include <core/board/board.hpp>

#include <chrono>
#include <optional>

namespace pretahovana {

/// Supplies side-relative leaf scores to search under an absolute steady-clock deadline.
template <class Geometry = CompetitionGeometry>
class ILeafEvaluator {
public:
    using Deadline = std::chrono::steady_clock::time_point;
    virtual ~ILeafEvaluator() = default;

    /// Cheap, bounded evaluators can let search visit several nodes between clock reads.
    virtual bool supports_periodic_deadline_checks() const {
        return false;
    }

    /// Score from the mover's perspective. Classical evaluators may rank nonterminal leaves
    /// in fractions of a stone. All leaves at a fixed horizon have the same number of empties,
    /// so a terminal search compares only actual stone margins. Absolute scores must be strictly
    /// less than INT_MAX to allow open search windows and negation. A missing score interrupts search.
    virtual std::optional<int> evaluate_leaf(const Board<Geometry>& board, Side side,
                                             Deadline deadline) const = 0;
};

} // namespace pretahovana
