#pragma once

#include <http/client/timeouts.hpp>
#include <llm/provider.hpp>
#include <llm/token_pricing.hpp>

#include <filesystem>
#include <memory>

namespace pretahovana::llm {

// Experiment settings only. The selected provider obtains its credentials separately.
struct ProviderConfig {
    ProviderKind provider;
    std::string endpoint;
    ModelConfig model;
    std::optional<TokenPricing> pricing;
};

ProviderConfig parse_provider_config(const nlohmann::json& settings);
// Explicit settings override file values. Switching providers drops the old endpoint.
ProviderConfig load_provider_config(const std::filesystem::path& file,
                                    const nlohmann::json& overrides = nlohmann::json::object());
std::unique_ptr<Provider> make_provider(const ProviderConfig& config, http::Timeouts timeouts = {});

} // namespace pretahovana::llm
