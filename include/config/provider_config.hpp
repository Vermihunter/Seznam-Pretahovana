#pragma once

#include <llm/provider.hpp>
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
ProviderConfig load_provider_config(const std::filesystem::path& file);
std::unique_ptr<Provider> make_provider(const ProviderConfig& config);

} // namespace pretahovana::llm
