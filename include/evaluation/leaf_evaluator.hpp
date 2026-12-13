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

    /// One point is one stone of margin for the side to move. A missing score interrupts this iteration.
    virtual std::optional<int> evaluate_leaf(const Board<Geometry>& board, Side side,
                                             Deadline deadline) const = 0;
};

} // namespace pretahovana
