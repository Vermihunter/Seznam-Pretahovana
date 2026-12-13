#pragma once

#include <core/board/board_text.hpp>
#include <search/alphabeta/alpha_beta_options.hpp>
#include <search/mcts/mcts_options.hpp>
#include <tournament/reporting/llm_report.hpp>
#include <tournament/reporting/mcts_statistics_json.hpp>
#include <tournament/reporting/tournament_statistics.hpp>

#include <nlohmann/json.hpp>

namespace pretahovana {

// Identify the model and inference settings used for one seat.
struct TournamentModelConfig {
    std::string checkpoint;
    std::string id;
    std::string device;
    bool policy_ordering;
};

// Capture the settings for the player assigned to a tournament seat.
struct TournamentPlayerConfig {
    std::string type;
    std::optional<std::uint32_t> seed;
    std::optional<AlphaBetaOptions> search;
    std::optional<TournamentModelConfig> model;
    std::optional<MctsOptions> mcts;
    std::uint64_t node_limit = std::numeric_limits<std::uint64_t>::max();
    std::optional<TournamentLlmConfig> llm;
};

// Describe the opening schedule and the two configured players.
struct TournamentConfig {
    std::uint32_t opening_seed;
    TournamentPlayerConfig a;
    TournamentPlayerConfig b;
    std::optional<std::chrono::nanoseconds> move_budget;
    std::size_t max_workers = 1;
};

namespace detail {
// Combine the per-game records with the configuration and aggregate statistics.
std::string format_tournament_report(const TournamentConfig& config, nlohmann::json records,
                                     const TournamentStatistics& totals, const LlmStatistics& llm_a,
                                     const LlmStatistics& llm_b);
} // namespace detail

// Export results in paired schedule order. The caller supplies the settings used for the run.
template <class Geometry>
std::string export_tournament(const TournamentConfig& config,
                              const std::vector<GameResult<Geometry>>& games) {
    using Json = nlohmann::json;
    const auto side = [](std::optional<Side> value) -> Json {
        if (!value)
            return nullptr;
        return *value == Side::first ? "first" : "second";
    };

    LlmStatistics llm_a, llm_b;
    Json records = Json::array();
    for (std::size_t i = 0; i < games.size(); ++i) {
        const auto& game = games[i];
        auto record_llm = [&](Side mover, const llm::MoveDecision& decision,
                              bool timed_out = false) {
            const bool is_a = (mover == Side::first) == (i % 2 == 0);
            (is_a ? llm_a : llm_b).record(decision, timed_out);
            const auto& seat = is_a ? config.a : config.b;
            return llm_move_report(decision, seat.llm ? seat.llm->pricing : std::nullopt);
        };
        Json moves = Json::array();
        for (const auto& turn : game.history) {
            moves.push_back({{"side", side(turn.mover)},
                             {"hole", turn.move.hole},
                             {"thinking_ns", std::chrono::duration_cast<std::chrono::nanoseconds>(
                                                 turn.thinking_time)
                                                 .count()}});
            if (turn.mcts)
                moves.back()["mcts"] = *turn.mcts;
            if (turn.llm)
                moves.back()["llm"] = record_llm(turn.mover, *turn.llm);
        }
        records.push_back(
            {{"opening_seed", config.opening_seed + static_cast<std::uint32_t>(i / 2)},
             {"first_player", i % 2 == 0 ? "a" : "b"},
             {"initial_board", encode_board(game.initial_board, Side::first)},
             {"final_board", encode_board(game.board, Side::first)},
             {"stones",
              {{"first", game.awarded_stones(Side::first)},
               {"second", game.awarded_stones(Side::second)}}},
             {"timed_out_by", side(game.timed_out_by)},
             {"illegal_move_by", side(game.illegal_move_by)},
             {"moves", std::move(moves)}});
        if (game.timeout_llm && game.timed_out_by)
            records.back()["timeout_llm"] = record_llm(*game.timed_out_by, *game.timeout_llm, true);
    }
    const auto totals = summarize_tournament(games);
    return detail::format_tournament_report(config, std::move(records), totals, llm_a, llm_b);
}

} // namespace pretahovana
