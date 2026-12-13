#pragma once

#include <core/board/board.hpp>

#include <chrono>
#include <optional>

namespace pretahovana {

template<class Geometry = CompetitionGeometry>
class ILeafEvaluator {
public:
    using Deadline = std::chrono::steady_clock::time_point;
    virtual ~ILeafEvaluator() = default;

    // One point is one stone of margin for the side to move. A missing score interrupts this iteration.
    virtual std::optional<int> evaluate_leaf(const Board<Geometry>& board, Side side, Deadline deadline) const = 0;
};

} // namespace pretahovana
