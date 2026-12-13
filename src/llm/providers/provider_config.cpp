#include <config/provider_config.hpp>
#include <llm/providers/ollama_provider.hpp>
#include <llm/providers/openai_provider.hpp>

#include <cmath>
#include <fstream>
#include <limits>
#include <set>
#include <stdexcept>
#include <string_view>

namespace pretahovana::llm {
namespace {
using Json = nlohmann::json;

template <class T>
std::optional<T> option(const Json& settings, const char* field) {
    const auto it = settings.find(field);
    if (it == settings.end())
        return std::nullopt;
    try {
        return it->get<T>();
    } catch (const Json::exception&) {
        throw std::invalid_argument(std::string("Invalid type for ") + field);
    }
}

ProviderKind provider_kind(const Json& settings) {
    const auto provider = settings.find("provider");
    if (provider != settings.end()) {
        if (*provider == "ollama")
            return ProviderKind::ollama;
        if (*provider == "openai")
            return ProviderKind::openai;
    }
    throw std::invalid_argument("Select provider ollama or openai");
}

std::optional<TokenPricing> token_pricing(const Json& settings) {
    const auto it = settings.find("pricing");
    if (it == settings.end())
        return std::nullopt;
    if (!it->is_object() || it->size() != 2)
        throw std::invalid_argument(
            "pricing requires input_usd_per_million and output_usd_per_million");
    auto rate = [&](const char* key) {
        const auto value = it->find(key);
        if (value == it->end() || !value->is_number())
            throw std::invalid_argument(std::string("Invalid rate: ") + key);
        const double amount = value->get<double>();
        if (!std::isfinite(amount) || amount < 0)
            throw std::invalid_argument(std::string("Invalid rate: ") + key);
        return amount;
    };
    return TokenPricing{rate("input_usd_per_million"), rate("output_usd_per_million")};
}
} // namespace

ProviderConfig parse_provider_config(const Json& settings) {
    static const std::set<std::string_view> known{
        "provider", "endpoint",         "model", "temperature", "max_output_tokens",
        "top_p",    "reasoning_effort", "think", "pricing"};
    if (!settings.is_object())
        throw std::invalid_argument("Expected an LLM settings object");
    for (const auto& field : settings.items()) {
        if (!known.contains(field.key()))
            throw std::invalid_argument("Unsupported LLM setting: " + field.key());
    }

    const auto provider = provider_kind(settings);
    const auto default_endpoint =
        provider == ProviderKind::ollama ? "http://127.0.0.1:11434" : "https://api.openai.com";
    auto endpoint = option<std::string>(settings, "endpoint").value_or(default_endpoint);
    http::validate_origin(endpoint);
    if (provider == ProviderKind::openai && !endpoint.starts_with("https://")) {
        throw std::invalid_argument("OpenAI requires an HTTPS endpoint");
    }

    ModelConfig model{.name = option<std::string>(settings, "model").value_or("")};
    if (const auto it = settings.find("max_output_tokens"); it != settings.end()) {
        if (!it->is_number_unsigned() &&
            !(it->is_number_integer() && it->get<std::int64_t>() > 0)) {
            throw std::invalid_argument("max_output_tokens must be a positive integer");
        }
        const auto tokens = it->get<std::uint64_t>();
        if (tokens == 0 || tokens > std::numeric_limits<std::uint32_t>::max()) {
            throw std::invalid_argument("max_output_tokens is outside its supported range");
        }
        model.max_output_tokens = static_cast<std::uint32_t>(tokens);
    }
    model.temperature = option<double>(settings, "temperature");
    model.top_p = option<double>(settings, "top_p");
    model.reasoning_effort = option<std::string>(settings, "reasoning_effort");
    model.think = option<bool>(settings, "think");
    model.validate(provider);
    return {provider, std::move(endpoint), std::move(model), token_pricing(settings)};
}

ProviderConfig load_provider_config(const std::filesystem::path& file, const Json& overrides) {
    std::ifstream input(file);
    if (!input)
        throw std::runtime_error("Could not open LLM config: " + file.string());
    auto settings = Json::parse(input, nullptr, false);
    if (settings.is_discarded())
        throw std::invalid_argument("Invalid JSON in LLM config: " + file.string());
    if (!settings.is_object() || !overrides.is_object())
        throw std::invalid_argument("Expected an LLM settings object");
    if (overrides.contains("provider") && settings.contains("provider") &&
        overrides.at("provider") != settings.at("provider")) {
        settings.erase("endpoint");
    }
    settings.update(overrides);
    return parse_provider_config(settings);
}

std::unique_ptr<Provider> make_provider(const ProviderConfig& config, http::Timeouts timeouts) {
    config.model.validate(config.provider);
    switch (config.provider) {
    case ProviderKind::ollama:
        return std::make_unique<OllamaProvider>(config.endpoint, timeouts);
    case ProviderKind::openai:
        return std::make_unique<OpenAIProvider>(config.endpoint, timeouts);
    }
    throw std::invalid_argument("Unknown provider");
}

} // namespace pretahovana::llm
