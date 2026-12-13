#include "../common/evaluation_match.hpp"
#include <cli/common/cli_arguments.hpp>
#include <core/board/board_text.hpp>
#include <core/game/opening.hpp>
#include <evaluation/weighted_evaluator.hpp>
#include <players/classical/alpha_beta_player.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <iostream>
#include <set>
#include <vector>

namespace {
using namespace pretahovana;
using Json = nlohmann::json;
using Player = AlphaBetaPlayer<CompetitionGeometry, WeightedEvaluator<>>;
using Milliseconds = std::chrono::duration<double, std::milli>;

const std::chrono::milliseconds hard_cap{2951}; // The player reserves 1 ms to return.

Json game_record(const GameResult<CompetitionGeometry>& game, Side candidate_seat) {
    if (game.illegal_move_by)
        throw std::runtime_error("Player returned an illegal move");
    const auto peak_ms = [&](Side side) {
        auto peak = game.timed_out_by == side ? game.timeout_latency
                                              : std::chrono::steady_clock::duration{};
        for (const auto& turn : game.history)
            if (turn.mover == side)
                peak = std::max(peak, turn.thinking_time);
        return Milliseconds(peak).count();
    };
    const auto name = [](Side seat) { return seat == Side::first ? "first" : "second"; };
    return {{"candidate_seat", name(candidate_seat)},
            {"accepted_moves", game.history.size()},
            {"first_stones", game.awarded_stones(Side::first)},
            {"second_stones", game.awarded_stones(Side::second)},
            {"timeout_side", game.timed_out_by ? Json(name(*game.timed_out_by)) : Json(nullptr)},
            {"peak_ms_first", peak_ms(Side::first)},
            {"peak_ms_second", peak_ms(Side::second)}};
}

Json compare(const std::vector<std::uint32_t>& seeds) {
    AlphaBetaOptions options{.max_depth = 37, .table_bytes = 1024 * 1024};
    const WeightedEvaluator<> evaluator({.material = 1, .vulnerability = 1});
    Player baseline(options, evaluator);
    options.reuse_table_between_moves = true;
    Player candidate(options, evaluator);

    std::set<std::string> boards;
    std::vector<GameResult<CompetitionGeometry>> games;
    Json pairs = Json::array();
    for (const auto seed : seeds) {
        const auto opening = generate_opening(seed).board;
        const std::string board = encode_board(opening, Side::first);
        if (!boards.insert(board).second)
            throw std::invalid_argument("Duplicate opening at seed " + std::to_string(seed));
        Json pair{{"seed", seed}, {"opening", board}, {"games", Json::array()}};
        std::array<GameResult<CompetitionGeometry>, 2> results;
        // Alternate the order played. Statistics expect candidate-first first within each pair.
        const int start = pairs.size() % 2;
        for (const int seat : {start, 1 - start}) {
            const bool first = seat == 0;
            results[seat] = run_game(first ? candidate : baseline, first ? baseline : candidate,
                                     opening, Side::first, hard_cap);
            const auto row = game_record(results[seat], first ? Side::first : Side::second);
            std::cerr << "Seed " << seed << " " << row.dump() << std::endl;
            pair["games"].push_back(row);
        }
        games.push_back(std::move(results[0]));
        games.push_back(std::move(results[1]));
        pairs.push_back(std::move(pair));
    }
    const auto stats = summarize_tournament(games);
    return {{"max_depth", options.max_depth},
            {"table_bytes", options.table_bytes},
            {"hard_cap_ms", hard_cap.count()},
            {"search_budget_ms", hard_cap.count() - 1},
            {"workers", 1},
            {"evaluator", {{"material", 1}, {"vulnerability", 1}}},
            {"candidate", benchmark::player_report(stats.a, seeds.size())},
            {"baseline", benchmark::player_report(stats.b, seeds.size())},
            {"mean_paired_margin", benchmark::mean_margin(stats, seeds.size())},
            {"pairs", std::move(pairs)}};
}
}

int main(int argc, char** argv) {
    try {
        if (argc < 2)
            throw std::invalid_argument("Usage: cache_reuse_match SEED [SEED ...]");
        std::vector<std::uint32_t> seeds;
        for (int i = 1; i < argc; ++i)
            seeds.push_back(pretahovana::cli::unsigned_number("seed", argv[i]));
        std::cout << compare(seeds).dump(2) << '\n';
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
