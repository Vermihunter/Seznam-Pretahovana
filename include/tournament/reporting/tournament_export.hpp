#pragma once

#include <search/alphabeta/alpha_beta_options.hpp>
#include <core/board/board_text.hpp>
#include <tournament/reporting/llm_report.hpp>
#include <search/mcts/mcts_options.hpp>
#include <tournament/reporting/mcts_statistics_json.hpp>
#include <tournament/reporting/tournament_statistics.hpp>
#include <nlohmann/json.hpp>

namespace pretahovana {

struct TournamentModelConfig {
    std::string checkpoint;
    std::string id;
    std::string device;
    bool policy_ordering;
};

struct TournamentPlayerConfig {
    std::string type;
    std::optional<std::uint32_t> seed;
    std::optional<AlphaBetaOptions> search;
    std::optional<TournamentModelConfig> model;
    std::optional<MctsOptions> mcts;
    std::uint64_t node_limit = std::numeric_limits<std::uint64_t>::max();
    std::optional<TournamentLlmConfig> llm;
};

struct TournamentConfig {
    std::uint32_t opening_seed;
    TournamentPlayerConfig a;
    TournamentPlayerConfig b;
    std::optional<std::chrono::nanoseconds> move_budget;
    std::size_t max_workers = 1;
};

// Export results in paired schedule order. The caller supplies the settings used for the run.
template<class Geometry>
std::string export_tournament(const TournamentConfig& config, const std::vector<GameResult<Geometry>>& games) {
    using Json = nlohmann::json;
    const auto player = [](const TournamentPlayerConfig& p) -> Json {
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
            config["model"] = {{"checkpoint", p.model->checkpoint}, {"id", p.model->id}, {"device", p.model->device}};
            if (p.type == "neural-alphabeta") config["policy_ordering"] = p.model->policy_ordering;
        }
        if (p.mcts) {
            config["exploration"] = p.mcts->uct_exploration;
            config["simulation_limit"] = p.mcts->simulation_limit;
            config["endgame_empties"] = p.mcts->endgame_empties;
            config["node_limit"] = p.node_limit;
            if (p.type == "mcts")
                config["rollout"] = p.mcts->rollout == RolloutStrategy::capture_gain ? "capture_gain" : "uniform_random";
        }
        return config;
    };
    const auto score = [](const TournamentScore& s) -> Json {
        return {{"stones", s.stones}, {"wins", s.wins}, {"timeouts", s.timeouts}};
    };
    const auto statistics = [&](const PlayerStatistics& p) -> Json {
        return {{"total", score(p.total())}, {"as_first", score(p.as_first)}, {"as_second", score(p.as_second)}};
    };
    const auto side = [](std::optional<Side> value) -> Json {
        if (!value) return nullptr;
        return *value == Side::first ? "first" : "second";
    };

    LlmStatistics llm_a, llm_b;
    Json records = Json::array();
    for (std::size_t i = 0; i < games.size(); ++i) {
        const auto& game = games[i];
        auto record_llm = [&](Side mover, const llm::MoveDecision& decision, bool timed_out = false) {
            const bool is_a = (mover == Side::first) == (i % 2 == 0);
            (is_a ? llm_a : llm_b).record(decision, timed_out);
            const auto& seat = is_a ? config.a : config.b;
            return llm_move_report(decision, seat.llm ? seat.llm->pricing : std::nullopt);
        };
        Json moves = Json::array();
        for (const auto& turn : game.history) {
            moves.push_back({{"side", side(turn.mover)}, {"hole", turn.move.hole},
                             {"thinking_ns", std::chrono::duration_cast<std::chrono::nanoseconds>(turn.thinking_time).count()}});
            if (turn.mcts) moves.back()["mcts"] = *turn.mcts;
            if (turn.llm) moves.back()["llm"] = record_llm(turn.mover, *turn.llm);
        }
        records.push_back({
            {"opening_seed", config.opening_seed + static_cast<std::uint32_t>(i / 2)},
            {"first_player", i % 2 == 0 ? "a" : "b"},
            {"initial_board", encode_board(game.initial_board, Side::first)},
            {"final_board", encode_board(game.board, Side::first)},
            {"stones", {{"first", game.awarded_stones(Side::first)}, {"second", game.awarded_stones(Side::second)}}},
            {"timed_out_by", side(game.timed_out_by)}, {"illegal_move_by", side(game.illegal_move_by)},
            {"moves", std::move(moves)}});
        if (game.timeout_llm && game.timed_out_by)
            records.back()["timeout_llm"] = record_llm(*game.timed_out_by, *game.timeout_llm, true);
    }
    const auto totals = summarize_tournament(games);
    Json report = {
        {"config", {{"opening_seed", config.opening_seed}, {"a", player(config.a)}, {"b", player(config.b)},
                    {"max_workers", config.max_workers}, {"game_count", games.size()},
                    {"move_budget_ns", config.move_budget ? Json(config.move_budget->count()) : Json(nullptr)}}},
        {"games", std::move(records)},
        {"statistics", {{"a", statistics(totals.a)}, {"b", statistics(totals.b)}}}};
    if (config.a.llm) report["statistics"]["a"]["llm"] = llm_statistics_report(llm_a, config.a.llm->pricing);
    if (config.b.llm) report["statistics"]["b"]["llm"] = llm_statistics_report(llm_b, config.b.llm->pricing);
    return report.dump();
}

} // namespace pretahovana
