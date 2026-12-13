#pragma once

#include <cstdint>
#include <optional>
#include <string>

namespace pretahovana::llm {

enum class ProviderKind { ollama, openai };

// Unset generation options use the selected model's defaults.
struct ModelConfig {
    std::string name;
    std::optional<double> temperature{};
    std::optional<std::uint32_t> max_output_tokens{};
    std::optional<double> top_p{};
    std::optional<std::string> reasoning_effort{};
    std::optional<bool> think{}; // Ollama's boolean alternative to an effort level.

    void validate(ProviderKind provider) const;
};

} // namespace pretahovana::llm
