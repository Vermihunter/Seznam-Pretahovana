#pragma once

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <variant>

namespace pretahovana::llm {

enum class ProviderErrorCode {
    cancelled,
    deadline_exceeded,
    invalid_request,
    unavailable,
    http_error,
    model_error,
    refused,
    incomplete,
    invalid_response,
};

struct ProviderError {
    ProviderErrorCode code;
    std::string message;
};

struct TokenUsage {
    std::optional<std::uint64_t> input_tokens;
    std::optional<std::uint64_t> output_tokens;
};

// Provider-reported durations for individual stages, when available.
struct InferenceTimings {
    std::optional<std::chrono::nanoseconds> load;
    std::optional<std::chrono::nanoseconds> prompt_evaluation;
    std::optional<std::chrono::nanoseconds> generation;
};

// A successful outcome carries the model's raw response text for the move validator.
struct InferenceResult {
    std::variant<std::string, ProviderError> outcome;
    std::optional<TokenUsage> usage{};
    std::optional<std::chrono::milliseconds> latency{};
    InferenceTimings timings{};
    // Measured by the client, only when perform_inference was actually called.
    std::optional<std::chrono::steady_clock::duration> request_latency{};
};

} // namespace pretahovana::llm
