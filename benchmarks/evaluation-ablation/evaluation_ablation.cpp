#include "../common/evaluation_match.hpp"
#include "held_out_positions.hpp"
#include "tuning_positions.hpp"
#include <core/board/board_text.hpp>
#include <evaluation/weighted_evaluator.hpp>
#include <players/classical/alpha_beta_player.hpp>

#include <nlohmann/json.hpp>

#include <charconv>
#include <chrono>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace {
using namespace pretahovana;
using namespace pretahovana::benchmark;
using Json = nlohmann::json;

constexpr AlphaBetaOptions search_options{.max_depth = 3};
constexpr auto move_budget = std::chrono::seconds(5);

struct Feature {
    std::string_view name;
    EvaluationWeights weights;
};

// Material stays at one. Each candidate adds one feature at unit weight.
constexpr Feature features[] = {
    {"permanent", {.permanent = 1}},
    {"vulnerability", {.vulnerability = 1}},
    {"capture_opportunities", {.capture_opportunities = 1}},
    {"connectivity", {.connectivity = 1}},
    {"corner", {.position = {.corner = 1}}},
    {"edge", {.position = {.edge = 1}}},
    {"interior", {.position = {.interior = 1}}},
    {"largest_capture", {.largest_capture = 1}},
    {"multi_capture_moves", {.multi_capture_moves = 1}},
};

struct Position {
    Board<> board;
    Side side;
};

struct Sample {
    unsigned seed;
    Position opening;
    Position midgame;
    Position endgame;
};

Position read_position(const Json& position) {
    return {decode_board(position.at("board").get<std::string>(), Side::first).value(),
            position.at("side") == "first" ? Side::first : Side::second};
}

std::vector<Sample> read_samples(const Json& games, int pairs) {
    if (pairs < 1 || static_cast<std::size_t>(pairs) > games.size())
        throw std::invalid_argument("Pair count must be between 1 and the number of openings");
    std::vector<Sample> samples;
    for (int i = 0; i < pairs; ++i) {
        const auto& game = games.at(i);
        const auto& positions = game.at("positions");
        samples.push_back({game.at("seed"), read_position(positions.at("opening")),
                           read_position(positions.at("midgame")),
                           read_position(positions.at("endgame"))});
    }
    return samples;
}

struct EvaluationCost {
    double ns_per_eval;
    std::int64_t checksum;
};

// Time evaluation alone, on the same opening, middle and end positions for every feature.
EvaluationCost measure_cost(const IEvaluator<>& evaluator, const std::vector<Sample>& samples) {
    constexpr int repetitions = 128;
    std::int64_t checksum = 0;
    const auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < repetitions; ++i) {
        for (const auto& game : samples) {
            for (const auto* position : {&game.opening, &game.midgame, &game.endgame})
                checksum += evaluator.evaluate(position->board, position->side);
        }
    }
    const std::chrono::duration<double, std::nano> elapsed =
        std::chrono::steady_clock::now() - start;
    return {elapsed.count() / (repetitions * 3 * samples.size()), checksum};
}

Json compare(const Feature& feature, const std::vector<Sample>& samples,
             const std::vector<MatchOpening>& openings) {
    const WeightedEvaluator<> evaluator(feature.weights);
    AlphaBetaPlayer<CompetitionGeometry, WeightedEvaluator<>> candidate(search_options, evaluator);
    AlphaBetaPlayer<> baseline(search_options);
    const auto stats = play_pairs(candidate, baseline, openings, move_budget);
    const auto cost = measure_cost(evaluator, samples);
    return {{"feature", feature.name},
            {"candidate", player_report(stats.a, samples.size())},
            {"baseline", player_report(stats.b, samples.size())},
            {"mean_margin", mean_margin(stats, openings.size())},
            {"ns_per_eval", cost.ns_per_eval},
            {"eval_checksum", cost.checksum}};
}

int parse_count(std::string_view text) {
    int count{};
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), count);
    if (error != std::errc{} || end != text.data() + text.size())
        throw std::invalid_argument("Pair count must be an integer");
    return count;
}
}

int main(int argc, char** argv) {
    try {
        if (argc < 3 || argc > 4)
            throw std::invalid_argument(
                "Usage: evaluation_ablation <tuning|held-out> <all|feature> [opening-pairs]");
        const std::string_view split = argv[1];
        const std::string_view selection = argv[2];
        if (split != "tuning" && split != "held-out")
            throw std::invalid_argument("Unknown dataset split");
        if (split == "held-out" && selection == "all")
            throw std::invalid_argument("Select a single feature before held-out validation");

        const auto dataset = Json::parse(split == "tuning" ? tuning_positions : held_out_positions);
        const auto& games = dataset.at("games");
        const auto samples =
            read_samples(games, argc == 4 ? parse_count(argv[3]) : static_cast<int>(games.size()));
        std::vector<MatchOpening> openings;
        for (const auto& game : samples)
            openings.push_back({game.seed, game.opening.board, game.opening.side});
        Json results = Json::array();
        for (const auto& feature : features) {
            if (selection == "all" || selection == feature.name)
                results.push_back(compare(feature, samples, openings));
        }
        if (results.empty())
            throw std::invalid_argument("Unknown evaluation feature");

        Json seeds = Json::array();
        for (const auto& sample : samples)
            seeds.push_back(sample.seed);
        const auto cost = measure_cost(MaterialEvaluator<>{}, samples);
        const Json report{{"dataset_version", dataset.at("version")},
                          {"split", split},
                          {"seeds", seeds},
                          {"games_per_feature", 2 * samples.size()},
                          {"depth", search_options.max_depth},
                          {"move_budget_ms", std::chrono::milliseconds(move_budget).count()},
                          {"baseline_ns_per_eval", cost.ns_per_eval},
                          {"baseline_eval_checksum", cost.checksum},
                          {"features", std::move(results)}};
        std::cout << report.dump(2) << '\n';
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
