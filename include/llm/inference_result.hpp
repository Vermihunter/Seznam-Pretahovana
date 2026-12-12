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

// A successful outcome carries the model's raw response text for the move validator.
struct InferenceResult {
    std::variant<std::string, ProviderError> outcome;
    std::optional<TokenUsage> usage;
    std::optional<std::chrono::milliseconds> latency;
};

} // namespace pretahovana::llm
