#pragma once

#include <llm/model_config.hpp>

#include <nlohmann/json.hpp>

#include <chrono>
#include <string>
#include <vector>

namespace pretahovana::llm {

enum class Role { system, user, assistant };

struct PromptMessage {
    Role role;
    std::string content;
};

// The absolute deadline covers the request body, HTTP transfer and response decoding.
struct InferenceRequest {
    std::vector<PromptMessage> messages;
    nlohmann::json response_schema;
    ModelConfig model;
    std::chrono::steady_clock::time_point deadline = std::chrono::steady_clock::time_point::max();
};

} // namespace pretahovana::llm
