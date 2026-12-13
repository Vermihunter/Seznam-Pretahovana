#pragma once

#include <llm/inference_request.hpp>

#include <stdexcept>
#include <string_view>

namespace pretahovana::llm::detail {

inline std::string_view role_name(Role role) {
    switch (role) {
    case Role::system:
        return "system";
    case Role::user:
        return "user";
    case Role::assistant:
        return "assistant";
    }
    throw std::invalid_argument("Unknown chat role");
}

// Both provider APIs accept ordered role/content message pairs.
inline nlohmann::json prompt_messages(const std::vector<PromptMessage>& prompt) {
    auto messages = nlohmann::json::array();
    for (const auto& message : prompt) {
        messages.push_back({{"role", role_name(message.role)}, {"content", message.content}});
    }
    return messages;
}

} // namespace pretahovana::llm::detail
