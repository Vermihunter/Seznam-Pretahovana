#pragma once

#include <nlohmann/json.hpp>

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace pretahovana::llm {

enum class Role { system, user, assistant };

struct PromptMessage {
    Role role;
    std::string content;
};

// Generation settings shared by local and hosted models. Unset options use the model's defaults.
struct ModelConfig {
    std::string name;
    std::optional<double> temperature;
    std::optional<std::uint32_t> max_output_tokens;
};

// All inputs for one move. Pass SearchLimits::deadline through unchanged.
struct InferenceRequest {
    std::vector<PromptMessage> messages;
    nlohmann::json response_schema;
    ModelConfig model;
    std::chrono::steady_clock::time_point deadline = std::chrono::steady_clock::time_point::max();
};

} // namespace pretahovana::llm
