#pragma once

#include <llm/inference_result.hpp>
#include <llm/prompt/move_response_validator.hpp>

namespace pretahovana::llm {

enum class MoveSource { terminal, model, fallback };
enum class SearchLimitReason { node_limit };
using FallbackReason = std::variant<ProviderErrorCode, MoveResponseError, SearchLimitReason>;

// Safe to export. The reply text and provider's free-form error message stay out of game history.
struct RequestMetrics {
    std::chrono::steady_clock::duration latency;
    TokenUsage usage;
    std::optional<ProviderErrorCode> error;
    std::optional<std::chrono::milliseconds> provider_latency;
    InferenceTimings timings;
};

// Describes the selected hole and why a local move was needed, if applicable.
struct MoveDecision {
    std::optional<Move> move;
    std::optional<FallbackReason> fallback_reason;
    std::optional<RequestMetrics> request;

    [[nodiscard]] MoveSource source() const {
        if (!move)
            return MoveSource::terminal;
        return fallback_reason ? MoveSource::fallback : MoveSource::model;
    }
};

} // namespace pretahovana::llm
