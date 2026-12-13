#pragma once

#include <evaluation/features/positional_evaluation.hpp>

#include <cstdint>

namespace pretahovana {

// Integer coefficients for the nonterminal estimate. Defaults to stone difference.
struct EvaluationWeights {
    std::int32_t material = 1;
    std::int32_t permanent{};
    std::int32_t
        vulnerability{}; // Positive rewards more vulnerable enemy stones than friendly ones.
    std::int32_t capture_opportunities{};
    std::int32_t connectivity{};
    PositionalWeights position{};
    std::int32_t largest_capture{};
    std::int32_t multi_capture_moves{};
};

} // namespace pretahovana
