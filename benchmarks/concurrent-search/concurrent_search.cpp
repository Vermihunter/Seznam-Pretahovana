#include "../common/evaluation_match.hpp"
#include "tuning_positions.hpp"
#include <core/board/board_text.hpp>
#include <evaluation/weighted_evaluator.hpp>
#include <players/classical/alpha_beta_player.hpp>
#include <players/classical/greedy_player.hpp>
#include <tournament/parallel_tournament.hpp>

#include <algorithm>
#include <charconv>
#include <fstream>
#include <iostream>
#include <thread>

namespace {
using namespace pretahovana;
using namespace pretahovana::benchmark;
using Clock = std::chrono::steady_clock;
using Milliseconds = std::chrono::duration<double, std::milli>;
using Json = nlohmann::json;

struct MoveSample {
    double latency_ms;
    std::uint64_t nodes;
    int depth;
};

// Each opening pair owns its player and sample buffer. Include attempts that time out.
class MeasuredSearch final : public IPlayer<> {
public:
    MeasuredSearch(int depth, std::vector<MoveSample>& samples)
        : player_({.max_depth = depth}, WeightedEvaluator<>({.vulnerability = 1})),
          samples_(samples) {}

    SearchResult choose_move(const Board<>& board, Side side, SearchLimits limits) override {
        const auto start = Clock::now();
        auto result = player_.choose_move(board, side, limits);
        const Milliseconds elapsed = Clock::now() - start;
        samples_.push_back({elapsed.count(), result.nodes_visited, result.completed_depth});
        return result;
    }

private:
    AlphaBetaPlayer<CompetitionGeometry, WeightedEvaluator<>> player_;
    std::vector<MoveSample>& samples_;
};

std::vector<MatchOpening> read_openings(const Json& games, int pairs) {
    if (pairs < 8 || static_cast<std::size_t>(pairs) > games.size())
        throw std::invalid_argument("Choose 8 to 50 opening pairs for the eight-worker comparison");
    std::vector<MatchOpening> openings;
    for (int i = 0; i < pairs; ++i) {
        const auto& game = games.at(i);
        const auto board = game.at("positions").at("opening").at("board").get<std::string>();
        openings.push_back(
            {game.at("seed"), decode_board(board, Side::first).value(), Side::first});
    }
    return openings;
}

Json move_report(const std::vector<std::vector<MoveSample>>& pairs) {
    std::vector<double> latencies;
    std::uint64_t nodes = 0;
    Json depths = Json::object();
    for (const auto& pair : pairs) {
        for (const auto& sample : pair) {
            latencies.push_back(sample.latency_ms);
            nodes += sample.nodes;
            const auto key = std::to_string(sample.depth);
            depths[key] = depths.value(key, 0) + 1;
        }
    }

    std::sort(latencies.begin(), latencies.end());
    // Nearest rank on the pooled search attempts from all workers.
    const auto percentile = [&](std::size_t percent) {
        return latencies.at((latencies.size() * percent + 99) / 100 - 1);
    };
    return {{"moves", latencies.size()},
            {"nodes", nodes},
            {"depth_counts", depths},
            {"latency_ms",
             {{"p50", percentile(50)},
              {"p95", percentile(95)},
              {"p99", percentile(99)},
              {"max", latencies.back()}}}};
}

Json run(const std::vector<MatchOpening>& openings, int workers, int depth,
         std::chrono::milliseconds budget) {
    std::vector<std::vector<MoveSample>> samples(openings.size());
    const auto start = Clock::now();
    const auto games = run_parallel_pairs(2 * openings.size(), workers, [&](std::size_t i) {
        samples[i].reserve(
            board_size); // At most one search attempt per remaining hole across the pair.
        MeasuredSearch search(depth, samples[i]);
        GreedyPlayer<> greedy;
        return play_opening_pair(openings[i], search, greedy, budget);
    });
    const std::chrono::duration<double> elapsed = Clock::now() - start;
    const auto scores = summarize_tournament(games);
    auto report = move_report(samples);
    report.update(Json{{"workers", workers},
                       {"games", games.size()},
                       {"wall_seconds", elapsed.count()},
                       {"games_per_second", games.size() / elapsed.count()},
                       {"search", player_report(scores.a, openings.size())},
                       {"greedy", player_report(scores.b, openings.size())}});
    return report;
}

int integer(std::string_view text) {
    int value{};
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (error != std::errc{} || end != text.data() + text.size())
        throw std::invalid_argument("Expected an integer argument");
    return value;
}

Json hardware() {
    Json result{{"architecture", BENCH_ARCHITECTURE},
                {"logical_cpus", std::thread::hardware_concurrency()}};
    std::ifstream cpuinfo("/proc/cpuinfo");
    for (std::string line; std::getline(cpuinfo, line);) {
        if (line.starts_with("model name") && line.find(": ") != std::string::npos) {
            result["cpu_model"] = line.substr(line.find(": ") + 2);
            break;
        }
    }
    return result;
}
}

int main(int argc, char** argv) {
    try {
        if (argc > 4)
            throw std::invalid_argument(
                "Usage: concurrent_search_benchmark [opening-pairs [depth [move-ms]]]");
        const int pairs = argc > 1 ? integer(argv[1]) : 16;
        const int depth = argc > 2 ? integer(argv[2]) : 6;
        const int ms = argc > 3 ? integer(argv[3]) : 25;
        if (depth < 1 || depth > board_size || ms < 0)
            throw std::invalid_argument(
                "Depth must be 1 to 37 and the move budget must be nonnegative");

        const auto dataset = Json::parse(tuning_positions);
        const auto openings = read_openings(dataset.at("games"), pairs);
        Json seeds = Json::array();
        for (const auto& opening : openings)
            seeds.push_back(opening.seed);
        Json runs = Json::array();
        for (int workers : {1, 2, 4, 8})
            runs.push_back(run(openings, workers, depth, std::chrono::milliseconds(ms)));

        const Json report{{"hardware", hardware()},
                          {"build",
                           {{"type", BENCH_BUILD_TYPE},
                            {"compiler", BENCH_COMPILER},
                            {"cxx_flags", BENCH_CXX_FLAGS},
                            {"cxx_standard", __cplusplus}}},
                          {"dataset_version", dataset.at("version")},
                          {"split", dataset.at("split")},
                          {"seeds", seeds},
                          {"weights", {{"material", 1}, {"vulnerability", 1}}},
                          {"opponent", "greedy"},
                          {"table_bytes_per_search", AlphaBetaOptions{}.table_bytes},
                          {"target_depth", depth},
                          {"move_budget_ms", ms},
                          {"runs", std::move(runs)}};
        std::cout << report.dump(2) << '\n';
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
