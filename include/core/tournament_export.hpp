#pragma once

#include <core/alpha_beta_options.hpp>
#include <core/board_text.hpp>
#include <core/mcts_options.hpp>
#include <core/mcts_statistics_json.hpp>
#include <core/tournament_statistics.hpp>
#include <nlohmann/json.hpp>

namespace pretahovana {

struct TournamentModelConfig {
    std::string checkpoint;
    std::string id;
    std::string device;
    bool policy_ordering;
};

struct TournamentLlmConfig {
    std::string provider;
    std::string model;
    std::string endpoint;
    std::chrono::milliseconds budget;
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
            config["llm"] = {{"provider", p.llm->provider}, {"model", p.llm->model}, {"endpoint", p.llm->endpoint},
                             {"budget_ms", p.llm->budget.count()}};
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

    Json records = Json::array();
    for (std::size_t i = 0; i < games.size(); ++i) {
        const auto& game = games[i];
        Json moves = Json::array();
        for (const auto& turn : game.history) {
            moves.push_back({{"side", side(turn.mover)}, {"hole", turn.move.hole},
                             {"thinking_ns", std::chrono::duration_cast<std::chrono::nanoseconds>(turn.thinking_time).count()}});
            if (turn.mcts) moves.back()["mcts"] = *turn.mcts;
        }
        records.push_back({
            {"opening_seed", config.opening_seed + static_cast<std::uint32_t>(i / 2)},
            {"first_player", i % 2 == 0 ? "a" : "b"},
            {"initial_board", encode_board(game.initial_board, Side::first)},
            {"final_board", encode_board(game.board, Side::first)},
            {"stones", {{"first", game.awarded_stones(Side::first)}, {"second", game.awarded_stones(Side::second)}}},
            {"timed_out_by", side(game.timed_out_by)}, {"illegal_move_by", side(game.illegal_move_by)},
            {"moves", std::move(moves)}});
    }
    const auto totals = summarize_tournament(games);
    Json report = {
        {"config", {{"opening_seed", config.opening_seed}, {"a", player(config.a)}, {"b", player(config.b)},
                    {"max_workers", config.max_workers}, {"game_count", games.size()},
                    {"move_budget_ns", config.move_budget ? Json(config.move_budget->count()) : Json(nullptr)}}},
        {"games", std::move(records)},
        {"statistics", {{"a", statistics(totals.a)}, {"b", statistics(totals.b)}}}};
    return report.dump();
}

} // namespace pretahovana
