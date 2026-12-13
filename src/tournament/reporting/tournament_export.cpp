#include <tournament/reporting/tournament_export.hpp>

namespace pretahovana::detail {
namespace {
using Json = nlohmann::json;

// Include settings only for the selected player implementation.
Json player_settings(const TournamentPlayerConfig& p) {
    Json config{{"type", p.type}, {"seed", p.seed ? Json(*p.seed) : Json(nullptr)}};
    if (p.search) {
        config["max_depth"] = p.search->max_depth;
        config["endgame_empties"] = p.search->endgame_empties;
        config["node_limit"] = p.search->node_limit;
        config["table_bytes"] = p.search->table_bytes;
    }
    if (p.llm) {
        config["node_limit"] = p.node_limit;
        config["llm"] = llm_settings_report(*p.llm);
    }
    if (p.model) {
        config["node_limit"] = p.node_limit;
        config["model"] = {
            {"checkpoint", p.model->checkpoint}, {"id", p.model->id}, {"device", p.model->device}};
        if (p.type == "neural-alphabeta") {
            config["policy_ordering"] = p.model->policy_ordering;
        }
    }
    if (p.mcts) {
        config["exploration"] = p.mcts->uct_exploration;
        config["simulation_limit"] = p.mcts->simulation_limit;
        config["endgame_empties"] = p.mcts->endgame_empties;
        config["node_limit"] = p.node_limit;
        if (p.type == "mcts") {
            config["rollout"] = p.mcts->rollout == RolloutStrategy::capture_gain ? "capture_gain"
                                                                                 : "uniform_random";
        }
    }
    return config;
}

// Write the score for one seat or both seats combined.
Json score(const TournamentScore& s) {
    return {{"stones", s.stones}, {"wins", s.wins}, {"timeouts", s.timeouts}};
}

// Report totals alongside the two seat-specific scores.
Json statistics(const PlayerStatistics& p) {
    return {{"total", score(p.total())},
            {"as_first", score(p.as_first)},
            {"as_second", score(p.as_second)}};
}

} // namespace

// Assemble the final report after all geometry-dependent records are available.
std::string format_tournament_report(const TournamentConfig& config, nlohmann::json records,
                                     const TournamentStatistics& totals, const LlmStatistics& llm_a,
                                     const LlmStatistics& llm_b) {
    const auto game_count = records.size();
    Json report = {{"config",
                    {{"opening_seed", config.opening_seed},
                     {"a", player_settings(config.a)},
                     {"b", player_settings(config.b)},
                     {"max_workers", config.max_workers},
                     {"game_count", game_count},
                     {"move_budget_ns",
                      config.move_budget ? Json(config.move_budget->count()) : Json(nullptr)}}},
                   {"games", std::move(records)},
                   {"statistics", {{"a", statistics(totals.a)}, {"b", statistics(totals.b)}}}};
    if (config.a.llm) {
        report["statistics"]["a"]["llm"] = llm_statistics_report(llm_a, config.a.llm->pricing);
    }
    if (config.b.llm) {
        report["statistics"]["b"]["llm"] = llm_statistics_report(llm_b, config.b.llm->pricing);
    }
    return report.dump();
}

} // namespace pretahovana::detail
