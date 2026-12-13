#pragma once

#include <training/reinforcement/candidate_tournament.hpp>
#include <training/reinforcement/reinforcement.hpp>

namespace pretahovana::cli {

struct ReinforceSettings {
    neural::ReinforcementOptions training;
    neural::CandidateTournamentOptions evaluation;
};

// Merge a partial experiment configuration with the project defaults.
nlohmann::json load_reinforce_config(const std::filesystem::path& overrides);
ReinforceSettings parse_reinforce_config(const nlohmann::json& config);

} // namespace pretahovana::cli
