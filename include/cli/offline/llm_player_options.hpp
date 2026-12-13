#pragma once

#include <cli/common/cli_arguments.hpp>
#include <config/provider_config.hpp>
#include <llm/llm_player.hpp>

namespace pretahovana::cli {

inline constexpr std::string_view llm_help =
    "\nLLM options for A (use --llm-b-... for B): --llm-a-config FILE, --llm-a-provider ollama|openai, "
    "--llm-a-model NAME, --llm-a-endpoint ORIGIN, --llm-a-budget-ms N (0 uses the fallback).";

struct LlmSeatOptions {
    std::filesystem::path file;
    nlohmann::json settings = nlohmann::json::object();
    std::optional<std::chrono::milliseconds> budget;

    bool parse(std::string_view field, std::string_view value) {
        if (field == "config")
            file = value;
        else if (field == "provider" || field == "model" || field == "endpoint")
            settings[std::string(field)] = value;
        else if (field == "budget-ms")
            budget = std::chrono::milliseconds(unsigned_number(field, value));
        else
            return false;
        return true;
    }

    bool specified() const {
        return !file.empty() || !settings.empty() || budget.has_value();
    }

    llm::ProviderConfig provider_config() const {
        return file.empty() ? llm::parse_provider_config(settings)
                            : llm::load_provider_config(file, settings);
    }
};

} // namespace pretahovana::cli
