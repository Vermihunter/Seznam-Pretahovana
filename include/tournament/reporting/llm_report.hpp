#pragma once

#include <llm/model_config.hpp>
#include <llm/move_decision.hpp>
#include <llm/token_pricing.hpp>

#include <nlohmann/json_fwd.hpp>

namespace pretahovana {

struct TournamentLlmConfig {
    std::string provider;
    llm::ModelConfig model;
    std::string endpoint;
    std::chrono::milliseconds budget;
    std::string prompt_version;
    std::optional<llm::TokenPricing> pricing;
};

// Counts accepted moves separately from requests, which can also incur cost on a game timeout.
struct LlmStatistics {
    std::size_t model_moves{}, fallback_moves{}, invalid_responses{}, deadlines{},
        provider_errors{}, requests{};
    llm::TokenUsage usage{0,
                          0}; // A missing count on any dispatched request makes that total unknown.
    std::chrono::steady_clock::duration total_latency{};

    void record(const llm::MoveDecision& decision, bool timed_out = false);
    std::size_t moves() const {
        return model_moves + fallback_moves;
    }
};

nlohmann::json llm_settings_report(const TournamentLlmConfig& config);
nlohmann::json llm_move_report(const llm::MoveDecision& decision,
                               const std::optional<llm::TokenPricing>& pricing);
nlohmann::json llm_statistics_report(const LlmStatistics& stats,
                                     const std::optional<llm::TokenPricing>& pricing);

} // namespace pretahovana
