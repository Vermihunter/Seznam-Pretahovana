#include "../common/evaluation_match.hpp"
#include "held_out_positions.hpp"
#include "tuning_positions.hpp"
#include <core/board/board_text.hpp>
#include <core/game/opening.hpp>
#include <evaluation/weighted_evaluator.hpp>
#include <players/classical/alpha_beta_player.hpp>

#include <algorithm>
#include <fstream>
#include <iostream>
#include <limits>
#include <optional>
#include <set>

namespace {
using namespace pretahovana;
using namespace pretahovana::benchmark;
using Json = nlohmann::json;

struct Weights {
    int vulnerability;
    int largest_capture;
    int capture_opportunities;

    EvaluationWeights evaluation() const {
        return {.vulnerability = vulnerability,
                .capture_opportunities = capture_opportunities,
                .largest_capture = largest_capture};
    }

    Json report() const {
        return {{"material", 1},
                {"vulnerability", vulnerability},
                {"largest_capture", largest_capture},
                {"capture_opportunities", capture_opportunities}};
    }

    bool operator==(const Weights&) const = default;
};

constexpr Weights baseline_weights{1, 0, 0};

int read_integer(const Json& value, const char* field) {
    if (value.is_number_unsigned()) {
        const auto n = value.get<std::uint64_t>();
        if (n <= std::numeric_limits<int>::max())
            return static_cast<int>(n);
    } else if (value.is_number_integer()) {
        const auto n = value.get<std::int64_t>();
        if (n >= std::numeric_limits<int>::min() && n <= std::numeric_limits<int>::max())
            return static_cast<int>(n);
    }
    throw std::invalid_argument(std::string("Expected a signed 32-bit integer in ") + field);
}

std::vector<int> axis(const Json& grid, const char* field) {
    const auto& values = grid.at(field);
    if (!values.is_array() || values.empty())
        throw std::invalid_argument(std::string("Expected a nonempty weight array for ") + field);
    std::vector<int> weights;
    for (const auto& value : values) {
        const int weight = read_integer(value, field);
        if (std::find(weights.begin(), weights.end(), weight) != weights.end())
            throw std::invalid_argument(std::string("Duplicate weight in ") + field);
        weights.push_back(weight);
    }
    return weights;
}

struct Experiment {
    AlphaBetaOptions search;
    std::chrono::milliseconds move_budget;
    int pairs;
    std::vector<Weights> candidates;
};

Experiment read_config(const Json& config, int available_pairs) {
    const int depth = read_integer(config.at("depth"), "depth");
    const int ms = read_integer(config.at("move_budget_ms"), "move_budget_ms");
    const int pairs = read_integer(config.at("pairs"), "pairs");
    if (depth < 1 || depth > board_size || ms < 1 || pairs < 1 || pairs > available_pairs)
        throw std::invalid_argument("Check depth, move_budget_ms and available opening pairs");
    const auto& grid = config.at("grid");
    if (config.size() != 4 || grid.size() != 3)
        throw std::invalid_argument("Unexpected configuration fields");
    const auto vulnerability_weights = axis(grid, "vulnerability");
    const auto largest_capture_weights = axis(grid, "largest_capture");
    const auto opportunity_weights = axis(grid, "capture_opportunities");
    Experiment experiment{{.max_depth = depth}, std::chrono::milliseconds(ms), pairs, {}};
    for (int vulnerability : vulnerability_weights) {
        for (int largest : largest_capture_weights) {
            for (int opportunities : opportunity_weights)
                experiment.candidates.push_back({vulnerability, largest, opportunities});
        }
    }
    return experiment;
}

std::vector<MatchOpening> tuning_openings(const Json& games, int pairs) {
    std::vector<MatchOpening> result;
    for (int i = 0; i < pairs; ++i) {
        const auto& game = games.at(i);
        const auto text = game.at("positions").at("opening").at("board").get<std::string>();
        result.push_back({game.at("seed"), decode_board(text, Side::first).value(), Side::first});
    }
    return result;
}

// Reserve fresh validation boards, excluding every opening used by the earlier feature experiment.
std::vector<MatchOpening> validation_openings(const Json& tuning_games, int pairs) {
    std::set<std::string> used;
    const auto exclude = [&](const Json& games) {
        for (const auto& game : games)
            used.insert(game.at("positions").at("opening").at("board").get<std::string>());
    };
    exclude(tuning_games);
    exclude(Json::parse(held_out_positions).at("games"));
    std::vector<MatchOpening> result;
    for (unsigned seed = 45100; result.size() < static_cast<std::size_t>(pairs); ++seed) {
        auto board = generate_opening(seed).board;
        if (used.insert(encode_board(board, Side::first)).second)
            result.push_back({seed, board, Side::first});
    }
    return result;
}

struct Measurement {
    Weights weights;
    TournamentStatistics stats;
    std::size_t pairs;

    // A timed-out candidate already forfeits its stones and incurs a further board-sized penalty.
    double selection_score() const {
        return mean_margin(stats, pairs, board_size);
    }

    Json report() const {
        return {{"weights", weights.report()},
                {"selection_score", selection_score()},
                {"mean_margin", mean_margin(stats, pairs)},
                {"candidate", player_report(stats.a, pairs)},
                {"baseline", player_report(stats.b, pairs)}};
    }
};

Measurement measure(const Experiment& experiment, Weights weights,
                    const std::vector<MatchOpening>& openings) {
    using Player = AlphaBetaPlayer<CompetitionGeometry, WeightedEvaluator<>>;
    Player candidate(experiment.search, WeightedEvaluator<>(weights.evaluation()));
    Player baseline(experiment.search, WeightedEvaluator<>(baseline_weights.evaluation()));
    return {weights, play_pairs(candidate, baseline, openings, experiment.move_budget),
            openings.size()};
}

Json run(const Json& config) {
    const auto dataset = Json::parse(tuning_positions);
    const auto& games = dataset.at("games");
    const auto experiment = read_config(config, static_cast<int>(games.size()));
    const auto tuning = tuning_openings(games, experiment.pairs);
    const auto validation = validation_openings(games, experiment.pairs);
    Json candidates = Json::array();
    std::optional<Measurement> best;
    for (const auto weights : experiment.candidates) {
        const auto trial = measure(experiment, weights, tuning);
        if (!best || trial.selection_score() > best->selection_score() ||
            (trial.selection_score() == best->selection_score() && weights == baseline_weights))
            best = trial;
        candidates.push_back(trial.report());
    }

    Json seeds = Json::array();
    for (const auto& opening : tuning)
        seeds.push_back(opening.seed);
    Json fresh = Json::array();
    for (const auto& opening : validation)
        fresh.push_back(
            {{"seed", opening.seed}, {"board", encode_board(opening.board, Side::first)}});
    const auto confirmation = measure(experiment, best->weights, validation);
    return {{"config", config},
            {"dataset_version", dataset.at("version")},
            {"baseline_weights", baseline_weights.report()},
            {"timeout_penalty_stones", board_size},
            {"selected", best->weights.report()},
            {"tuning", {{"seeds", seeds}, {"candidates", candidates}}},
            {"validation", {{"openings", fresh}, {"result", confirmation.report()}}}};
}
}

int main(int argc, char** argv) {
    try {
        if (argc != 2)
            throw std::invalid_argument("Usage: weight_tuning <experiment.json>");
        std::ifstream input(argv[1]);
        if (!input)
            throw std::runtime_error(std::string("Could not read ") + argv[1]);
        std::cout << run(Json::parse(input)).dump(2) << '\n';
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
