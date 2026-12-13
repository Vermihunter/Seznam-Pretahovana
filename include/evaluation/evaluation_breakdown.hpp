#pragma once

#include <cstdint>

namespace pretahovana {

// Signed contributions from the requested side's perspective, before score clamping.
struct EvaluationBreakdown {
    std::int64_t material{};
    std::int64_t permanent{};
    std::int64_t vulnerability{};
    std::int64_t capture_opportunities{};
    std::int64_t connectivity{};
    std::int64_t position{};
    std::int64_t largest_capture{};
    std::int64_t multi_capture_moves{};

    constexpr std::int64_t total() const {
        return material + permanent + vulnerability + capture_opportunities + connectivity +
               position + largest_capture + multi_capture_moves;
    }
};

} // namespace pretahovana
