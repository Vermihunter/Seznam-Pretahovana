#include <llm/model_config.hpp>

#include <cmath>
#include <stdexcept>

namespace pretahovana::llm {

void ModelConfig::validate(ProviderKind provider) const {
    if (name.find_first_not_of(" \t\r\n") == std::string::npos)
        throw std::invalid_argument("model requires a name");
    if (max_output_tokens == 0)
        throw std::invalid_argument("max_output_tokens must be positive");
    if (temperature && (!std::isfinite(*temperature) || *temperature < 0 ||
                        (provider == ProviderKind::openai && *temperature > 2))) {
        throw std::invalid_argument("temperature must be nonnegative and at most 2 for OpenAI");
    }
    if (top_p && (!std::isfinite(*top_p) || *top_p < 0 || *top_p > 1)) {
        throw std::invalid_argument("top_p must be between 0 and 1");
    }
    if (think.has_value() && provider != ProviderKind::ollama)
        throw std::invalid_argument("think is only supported by Ollama");
    if (!reasoning_effort)
        return;
    if (think.has_value())
        throw std::invalid_argument("Choose either think or reasoning_effort");
    const auto& effort = *reasoning_effort;
    if (effort == "low" || effort == "medium" || effort == "high")
        return;
    if (provider == ProviderKind::openai &&
        (effort == "none" || effort == "minimal" || effort == "xhigh" || effort == "max"))
        return;
    throw std::invalid_argument("Unsupported reasoning_effort for the selected provider");
}

} // namespace pretahovana::llm
