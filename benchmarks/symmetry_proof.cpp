#include <cli/common/cli_arguments.hpp>
#include <core/board/board_text.hpp>
#include <evaluation/material_evaluator.hpp>
#include <search/alphabeta/alpha_beta.hpp>
#include <search/alphabeta/symmetry_transposition_table.hpp>

#include <nlohmann/json.hpp>

#include <bit>
#include <chrono>
#include <cstddef>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace {
using namespace pretahovana;
using Json = nlohmann::json;
using Clock = std::chrono::steady_clock;
using Milliseconds = std::chrono::milliseconds;

constexpr std::string_view replay_board = "x.o...o.o...ooo..x.oxx....xx..o.....o";
constexpr std::size_t bytes_per_mib = 1024 * 1024;

struct Workload {
    Board<> board;
    std::vector<Move> candidates;
    Milliseconds time_limit;
    std::size_t table_bytes;
};

Workload read_workload(int argc, char** argv) {
    if (argc == 4)
        throw std::invalid_argument("Supply at least one candidate hole with a custom board");
    const Milliseconds time_limit{argc > 1 ? cli::unsigned_number("milliseconds", argv[1])
                                           : 60'000};
    const auto table_mib = argc > 2 ? cli::unsigned_number("table-MiB", argv[2]) : 48;
    if (table_mib > std::numeric_limits<std::size_t>::max() / bytes_per_mib)
        throw std::invalid_argument("Table size exceeds address space");

    const auto board =
        decode_board(argc > 3 ? std::string_view(argv[3]) : replay_board, Side::second);
    if (!board)
        throw std::invalid_argument(
            "Expected a 37-hole board in hole-index order using x, o and .");
    std::vector<Move> candidates;
    if (argc <= 3) {
        candidates = {{4}, {9}, {16}, {22}, {28}, {32}, {33}};
    } else {
        for (int i = 4; i < argc; ++i) {
            const auto hole = cli::unsigned_number("candidate hole", argv[i]);
            if (hole >= board_size)
                throw std::invalid_argument("Candidate hole is outside the board");
            candidates.push_back(Move{static_cast<std::uint8_t>(hole)});
        }
    }
    Bitboard available = board->legal_moves();
    for (const Move move : candidates) {
        const auto mask = Bitboard{1} << move.hole;
        if (!(available & mask))
            throw std::invalid_argument("Occupied or duplicate candidate hole");
        available &= ~mask;
    }
    return {*board, std::move(candidates), time_limit, table_mib * bytes_per_mib};
}

// Count full-key matches, including entries used only for move ordering.
template <class Table>
struct MeasuredTable {
    Table table;
    mutable std::uint64_t probes{};
    mutable std::uint64_t hits{};

    std::optional<TranspositionEntry> lookup(const PositionKey& key) const {
        ++probes;
        auto entry = table.lookup(key);
        if (entry)
            ++hits;
        return entry;
    }
    void store(const TranspositionEntry& entry) {
        table.store(entry);
    }
};

template <class Table>
Json prove(const Board<>& child, Side next, const Workload& workload) {
    MeasuredTable<Table> cache{Table{workload.table_bytes}};
    const SearchLimits limits{.deadline = Clock::now() + workload.time_limit};
    // Search from the opponent's perspective to the last hole. A margin below zero
    // proves that x wins. The one-point window suffices to classify the outcome.
    const auto result = detail::alpha_beta_iteration<CompetitionGeometry, MeasuredTable<Table>>(
        child, next, std::popcount(child.legal_moves()), MaterialEvaluator<>{}, limits, -1, 0, {},
        &cache);
    const auto* completed = std::get_if<AlphaBetaResult>(&result);
    const char* status = "unknown";
    if (completed)
        status = completed->score < 0 ? "win" : "loss";
    return std::visit(
        [&](const auto& search) -> Json {
            const std::chrono::duration<double, std::milli> elapsed = search.elapsed;
            return {{"status", status},
                    {"nodes", search.nodes_visited},
                    {"cache_probes", cache.probes},
                    {"cache_hits", cache.hits},
                    {"elapsed_ms", elapsed.count()}};
        },
        result);
}

Json compare(const Workload& workload) {
    Json results = Json::array();
    bool raw_first = true;
    for (const Move move : workload.candidates) {
        auto child = workload.board;
        const Side next = child.play_unchecked(Side::second, move);
        Json row = {{"hole", move.hole}, {"first_variant", raw_first ? "raw" : "canonical"}};
        if (raw_first)
            row["raw"] = prove<TranspositionTable>(child, next, workload);
        row["canonical"] =
            prove<SymmetryTranspositionTable<CompetitionGeometry>>(child, next, workload);
        if (!raw_first)
            row["raw"] = prove<TranspositionTable>(child, next, workload);
        const auto& raw = row["raw"]["status"];
        const auto& canonical = row["canonical"]["status"];
        if (raw != "unknown" && canonical != "unknown" && raw != canonical)
            throw std::runtime_error("Conflicting proofs for hole " + std::to_string(move.hole));
        std::cerr << "Hole " << int(move.hole) << ": raw " << raw << ", canonical " << canonical
                  << '\n';
        results.push_back(std::move(row));
        raw_first = !raw_first;
    }
    return {{"board", encode_board(workload.board, Side::second)},
            {"side_to_move", "x"},
            {"time_limit_ms", workload.time_limit.count()},
            {"table_bytes_per_search", workload.table_bytes},
            {"compiler", BENCH_COMPILER},
            {"build_type", BENCH_BUILD_TYPE},
            {"cxx_flags", BENCH_CXX_FLAGS},
            {"results", std::move(results)}};
}
}

int main(int argc, char** argv) {
    try {
        std::cout << compare(read_workload(argc, argv)).dump(2) << '\n';
    } catch (const std::exception& error) {
        std::cerr << error.what()
                  << "\nUsage: symmetry_proof [milliseconds [table-MiB [board hole ...]]]\n";
        return 1;
    }
}
