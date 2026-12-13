#include "tuning_positions.hpp"
#include <core/board/board_text.hpp>
#include <evaluation/material_evaluator.hpp>
#include <search/alphabeta/iterative_deepening.hpp>

#include <nlohmann/json.hpp>

#include <chrono>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
using namespace pretahovana;
using Json = nlohmann::json;

constexpr int target_depth = 6;
constexpr std::uint64_t node_limit = 2'000'000;
constexpr std::size_t cache_bytes = 1024 * 1024;

struct Measurement {
    IterativeDeepeningResult search;
    std::chrono::duration<double> elapsed;

    Json report() const {
        return {{"move", search.move.value().hole},
                {"score", search.score.value()},
                {"completed_depth", search.completed_depth},
                {"nodes", search.nodes_visited},
                {"cutoffs", search.cutoffs},
                {"wall_ms", elapsed.count() * 1000},
                {"nodes_per_second", search.nodes_visited / elapsed.count()}};
    }
};

Measurement measure(const Board<>& board, Side side, std::size_t table_bytes) {
    using Clock = std::chrono::steady_clock;
    const auto start = Clock::now();
    auto search = iterative_deepening(board, side, MaterialEvaluator<>{},
                                      {.node_limit = node_limit}, target_depth, table_bytes);
    const auto elapsed = Clock::now() - start;
    return {std::move(search), elapsed};
}

Json compare(const Board<>& board, Side side, unsigned seed, const char* phase) {
    // Alternate which variant runs first across seeds.
    const bool cached_first = seed % 2 == 0;
    const auto first = measure(board, side, cached_first ? cache_bytes : 0);
    const auto second = measure(board, side, cached_first ? 0 : cache_bytes);
    const auto label = std::string(phase) + " at seed " + std::to_string(seed);
    if (first.search.completed_depth != target_depth ||
        second.search.completed_depth != target_depth)
        throw std::runtime_error("Incomplete benchmark search for " + label);
    if (first.search.score != second.search.score || first.search.move != second.search.move)
        throw std::runtime_error("Search variants disagree for " + label);

    return {{"seed", seed},
            {"phase", phase},
            {"board", encode_board(board, side)},
            {"side", side == Side::first ? "first" : "second"},
            {"target_depth", target_depth},
            {"uncached", (cached_first ? second : first).report()},
            {"cached", (cached_first ? first : second).report()}};
}

void benchmark_game(Json& positions, const Json& game) {
    for (const char* phase : {"opening", "midgame", "endgame"}) {
        const auto& position = game.at("positions").at(phase);
        const auto board =
            decode_board(position.at("board").get<std::string>(), Side::first).value();
        const Side side = position.at("side") == "first" ? Side::first : Side::second;
        positions.push_back(compare(board, side, game.at("seed").get<unsigned>(), phase));
    }
}
}

int main() {
    try {
        Json positions = Json::array();
        const Json dataset = Json::parse(tuning_positions);
        // Keep the original five-opening workload for comparisons across revisions.
        for (int i = 0; i < 5; ++i)
            benchmark_game(positions, dataset.at("games").at(i));
        const Json report{{"build_type", BENCH_BUILD_TYPE},
                          {"compiler", BENCH_COMPILER},
                          {"cxx_flags", BENCH_CXX_FLAGS},
                          {"cxx_standard", __cplusplus},
                          {"node_limit", node_limit},
                          {"cached_table_bytes", cache_bytes},
                          {"dataset_version", dataset.at("version")},
                          {"split", dataset.at("split")},
                          {"positions", std::move(positions)}};
        std::cout << report.dump(2) << '\n';
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
