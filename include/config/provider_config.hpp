#pragma once

#include <llm/provider.hpp>
#include <http/timeouts.hpp>
#include <filesystem>
#include <memory>

namespace pretahovana::llm {

// Experiment settings only. The selected provider obtains its credentials separately.
struct ProviderConfig {
    ProviderKind provider;
    std::string endpoint;
    ModelConfig model;
};

ProviderConfig parse_provider_config(const nlohmann::json& settings);
// Explicit settings override file values. Switching providers drops the old endpoint.
ProviderConfig load_provider_config(const std::filesystem::path& file,
                                    const nlohmann::json& overrides = nlohmann::json::object());
std::unique_ptr<Provider> make_provider(const ProviderConfig& config, http::Timeouts timeouts = {});

} // namespace pretahovana::llm
