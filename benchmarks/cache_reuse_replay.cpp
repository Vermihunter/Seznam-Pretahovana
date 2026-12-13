#include <cli/common/cli_arguments.hpp>
#include <core/board/board_text.hpp>
#include <evaluation/weighted_evaluator.hpp>
#include <players/classical/alpha_beta_player.hpp>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <exception>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {
using namespace pretahovana;
using namespace std::chrono;
using Json = nlohmann::json;
using Player = AlphaBetaPlayer<CompetitionGeometry, WeightedEvaluator<>>;

Json choose(Player& player, const Board<>& board, milliseconds cap) {
    const auto start = steady_clock::now();
    const auto choice = player.choose_move(board, Side::second, {start + cap});
    const auto wall = steady_clock::now() - start;
    if (!choice.move || !(board.legal_moves() & (Bitboard{1} << choice.move->hole)))
        throw std::runtime_error("Player returned no legal move");

    Json result = {{"hole", choice.move->hole},
                   {"depth", choice.completed_depth},
                   {"nodes", choice.nodes_visited},
                   {"wall_us", duration_cast<microseconds>(wall).count()},
                   {"exceeded_cap", wall > cap}};
    if (choice.exact_score)
        result["exact_margin"] = *choice.exact_score;
    return result;
}

// Label moves only when replay analysis or a completed terminal search proves the outcome.
const char* proven_outcome(const Json& fixture, unsigned ply, const Json& choice) {
    const auto key = std::to_string(ply);
    if (choice.contains("exact_margin")) {
        const auto margin = choice.at("exact_margin").get<int>();
        const auto& expected = fixture.at("exact_margins");
        if (expected.contains(key) && expected.at(key) != margin)
            throw std::runtime_error(
                "Exact root evaluation disagrees with independently solved replay");
        return margin > 0 ? "win" : "loss";
    }

    const auto& all_lose = fixture.at("all_moves_lose");
    if (std::find(all_lose.begin(), all_lose.end(), ply) != all_lose.end())
        return "loss";

    const auto known_losses = fixture.at("proven_losing_moves").value(key, std::vector<unsigned>{});
    const auto hole = choice.at("hole").get<unsigned>();
    return std::find(known_losses.begin(), known_losses.end(), hole) != known_losses.end()
               ? "loss"
               : "unknown";
}

Json replay(const Json& fixture, milliseconds cap, bool warm_first) {
    const WeightedEvaluator<> evaluator({.material = 1, .vulnerability = 1});
    AlphaBetaOptions options{.max_depth = 37, .table_bytes = 1024 * 1024};
    Player cold(options, evaluator);
    options.reuse_table_between_moves = true;
    Player warm(options, evaluator);
    cold.reset();
    warm.reset();

    Board<> board;
    Side side = Side::first;
    Json turns = Json::array();
    const auto moves = fixture.at("moves").get<std::vector<unsigned>>();
    if (moves.size() != CompetitionGeometry::board_size)
        throw std::runtime_error("Incomplete replay");
    for (unsigned ply = 0; ply < moves.size(); ++ply) {
        const auto played = moves[ply];
        if (played >= CompetitionGeometry::board_size ||
            !(board.legal_moves() & (Bitboard{1} << played)))
            throw std::runtime_error("Invalid replay move");

        if (side == Side::second && ply >= 5) {
            Json row = {{"ply", ply},
                        {"recorded", played},
                        {"first_searched", warm_first ? "warm" : "cold"}};
            if (warm_first) {
                row["warm"] = choose(warm, board, cap);
                row["cold"] = choose(cold, board, cap);
            } else {
                row["cold"] = choose(cold, board, cap);
                row["warm"] = choose(warm, board, cap);
            }
            auto& warm_move = row.at("warm");
            auto& cold_move = row.at("cold");
            warm_move["outcome"] = proven_outcome(fixture, ply, warm_move);
            cold_move["outcome"] = proven_outcome(fixture, ply, cold_move);
            if (warm_move.contains("exact_margin") && cold_move.contains("exact_margin") &&
                warm_move.at("exact_margin") != cold_move.at("exact_margin"))
                throw std::runtime_error("Players disagree on an exact root evaluation");
            turns.push_back(std::move(row));
            warm_first = !warm_first;
        }
        // Both searches follow the recorded trajectory even after they choose differently.
        side = board.play_unchecked(side, Move{static_cast<std::uint8_t>(played)});
    }
    if (encode_board(board, Side::second) != fixture.at("final_board").get<std::string>())
        throw std::runtime_error("Bad final board");
    std::cerr << "Replayed " << fixture.at("result") << '\n';
    return {{"recorded_result", fixture.at("result")}, {"turns", turns}};
}
} // namespace

int main(int argc, char** argv) {
    try {
        if (argc != 2 && argc != 3)
            throw std::runtime_error("Usage: cache_reuse_replay fixture.json [hard-cap-ms]");
        std::ifstream input(argv[1]);
        const auto fixtures = Json::parse(input);
        const std::chrono::milliseconds cap(
            argc == 3 ? pretahovana::cli::unsigned_number("hard-cap-ms", argv[2]) : 2951);
        Json results = Json::array();
        for (const auto& fixture : fixtures)
            results.push_back(replay(fixture, cap, results.size() % 2 == 1));
        std::cout << Json({{"hard_cap_ms", cap.count()},
                           {"table_mib", 1},
                           {"max_depth", 37},
                           {"games", results}})
                         .dump(2)
                  << '\n';
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
