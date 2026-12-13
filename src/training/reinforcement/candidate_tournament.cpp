#include "held_out_positions.hpp"
#include <core/board/board_text.hpp>
#include <core/geometry/hex_symmetry.hpp>
#include <evaluation/weighted_evaluator.hpp>
#include <neural/inference/torch_policy_value_predictor.hpp>
#include <players/classical/alpha_beta_player.hpp>
#include <players/classical/mcts_player.hpp>
#include <players/neural/neural_mcts_player.hpp>
#include <search/alphabeta/position_key.hpp>
#include <tournament/reporting/tournament_statistics.hpp>
#include <training/reinforcement/candidate_tournament.hpp>

namespace pretahovana::neural {
namespace fs = std::filesystem;
namespace {
using Json = nlohmann::json;
using Game = GameResult<CompetitionGeometry>;

struct EvaluationOpening {
    Board<> board;
    unsigned seed;
    std::uint64_t group;
};

std::vector<EvaluationOpening> select_openings(unsigned count,
                                               const std::set<std::uint64_t>& excluded) {
    const auto fixture = Json::parse(held_out_positions);
    std::vector<EvaluationOpening> selected;
    for (const auto& game : fixture.at("games")) {
        const auto& text =
            game.at("positions").at("opening").at("board").get_ref<const std::string&>();
        const auto board = decode_board(text, Side::first).value();
        const auto group = PositionKey::from(board, Side::first).hash();
        const bool seen_in_training =
            std::ranges::any_of(HexSymmetry<>::all(), [&](const auto& symmetry) {
                PositionKey key{symmetry.transform(board.first_stones()),
                                symmetry.transform(board.second_stones()), board_size};
                return excluded.contains(key.hash());
            });
        if (seen_in_training)
            continue;
        selected.push_back({board, game.at("seed").get<unsigned>(), group});
        if (selected.size() == count)
            return selected;
    }
    throw std::invalid_argument("Requested more opening pairs than eligible held-out boards");
}

struct FrozenPlayer {
    Json identity;
    NeuralMctsPlayer<> player;
};

FrozenPlayer load_player(const fs::path& path, const CandidateTournamentOptions& options) {
    auto checkpoint = load_model_checkpoint(path);
    Json identity{{"path", fs::canonical(path)},
                  {"id", checkpoint.model_id},
                  {"crc32", checkpoint.payload_crc32}};
    auto model = std::make_shared<TorchPolicyValuePredictor<>>(
        std::move(checkpoint.network), options.device, std::move(checkpoint.model_id));
    return {std::move(identity),
            NeuralMctsPlayer<>(options.mcts, model, options.alpha_beta.node_limit)};
}

struct Latency {
    std::chrono::steady_clock::duration total{};
    std::size_t moves{};

    void add(std::chrono::steady_clock::duration elapsed) {
        total += elapsed;
        ++moves;
    }
};

Json score(const TournamentScore& score, std::size_t games) {
    return {{"mean_stones", static_cast<double>(score.stones) / games},
            {"wins", score.wins},
            {"timeouts", score.timeouts}};
}

Json player_summary(const PlayerStatistics& stats, std::size_t pairs, const Latency& latency) {
    auto result = score(stats.total(), 2 * pairs);
    result["as_first"] = score(stats.as_first, pairs);
    result["as_second"] = score(stats.as_second, pairs);
    result["moves"] = latency.moves;
    const auto ms = std::chrono::duration<double, std::milli>(latency.total).count();
    result["mean_move_ms"] = latency.moves ? Json(ms / latency.moves) : Json(nullptr);
    return result;
}

std::optional<Json> play_match(IPlayer<>& candidate, IPlayer<>& opponent,
                               const std::vector<EvaluationOpening>& openings,
                               const CandidateTournamentOptions& options, std::stop_token stop) {
    Json pairs = Json::array();
    PlayerStatistics candidate_stats, opponent_stats;
    Latency candidate_latency, opponent_latency;
    double sum_margins = 0;
    for (const auto& opening : openings) {
        std::vector<Game> games;
        for (const auto seat : {Side::first, Side::second}) {
            if (stop.stop_requested())
                return std::nullopt;
            auto& first = seat == Side::first ? candidate : opponent;
            auto& second = seat == Side::second ? candidate : opponent;
            const auto& game = games.emplace_back(
                run_game(first, second, opening.board, Side::first, options.move_time));
            if (game.illegal_move_by)
                throw std::runtime_error("Illegal evaluation move at seed " +
                                         std::to_string(opening.seed));
            for (const auto& move : game.history) {
                (move.mover == seat ? candidate_latency : opponent_latency).add(move.thinking_time);
            }
            if (game.timed_out_by) {
                (*game.timed_out_by == seat ? candidate_latency : opponent_latency)
                    .add(game.timeout_latency);
            }
        }
        const auto pair = summarize_tournament(games);
        const auto accumulate = [](TournamentScore& total, const TournamentScore& game) {
            total.stones += game.stones;
            total.wins += game.wins;
            total.timeouts += game.timeouts;
        };
        accumulate(candidate_stats.as_first, pair.a.as_first);
        accumulate(candidate_stats.as_second, pair.a.as_second);
        accumulate(opponent_stats.as_first, pair.b.as_first);
        accumulate(opponent_stats.as_second, pair.b.as_second);
        const double margin =
            (static_cast<double>(pair.a.total().stones) - pair.b.total().stones) / 2;
        sum_margins += margin;
        pairs.push_back({{"seed", opening.seed},
                         {"opening_group", opening.group},
                         {"candidate_first", pair.a.as_first.stones},
                         {"opponent_second", pair.b.as_second.stones},
                         {"candidate_second", pair.a.as_second.stones},
                         {"opponent_first", pair.b.as_first.stones},
                         {"mean_margin", margin}});
    }
    if (stop.stop_requested())
        return std::nullopt;
    return Json{{"games", 2 * openings.size()},
                {"candidate", player_summary(candidate_stats, openings.size(), candidate_latency)},
                {"opponent", player_summary(opponent_stats, openings.size(), opponent_latency)},
                {"mean_paired_margin", sum_margins / openings.size()},
                {"pairs", std::move(pairs)}};
}
} // namespace

std::optional<Json> evaluate_candidate(const fs::path& candidate_path,
                                       const fs::path& champion_path,
                                       const CandidateTournamentOptions& options,
                                       const std::set<std::uint64_t>& training_openings,
                                       std::stop_token stop) {
    options.mcts.validate();
    const auto& ab = options.alpha_beta;
    ab.validate();
    if (!options.opening_pairs || ab.node_limit < 2 ||
        (options.move_time && options.move_time->count() <= 0))
        throw std::invalid_argument(
            "Evaluation needs positive pairs, at least two nodes and a positive optional time limit");
    if (stop.stop_requested())
        return std::nullopt;
    const auto openings = select_openings(options.opening_pairs, training_openings);
    auto candidate = load_player(candidate_path, options);
    auto champion = load_player(champion_path, options);
    MctsPlayer<> mcts(options.mcts, ab.node_limit);
    AlphaBetaPlayer<CompetitionGeometry, WeightedEvaluator<>> alphabeta(
        ab, WeightedEvaluator<>({.material = 1, .vulnerability = 1}));

    Json matches = Json::object();
    const std::pair<std::string_view, IPlayer<>*> opponents[] = {
        {"champion", &champion.player}, {"mcts", &mcts}, {"alpha-beta-vulnerability", &alphabeta}};
    for (const auto& [name, opponent] : opponents) {
        auto result = play_match(candidate.player, *opponent, openings, options, stop);
        if (!result)
            return std::nullopt;
        matches[name] = std::move(*result);
    }
    Json boards = Json::array();
    for (const auto& opening : openings) {
        boards.push_back({{"seed", opening.seed},
                          {"opening_group", opening.group},
                          {"board", encode_board(opening.board, Side::first)}});
    }
    const auto& search = options.mcts;
    Json settings{
        {"fixture", "benchmark-positions/v1/held-out"},
        {"pairs", options.opening_pairs},
        {"device", options.device.str()},
        {"node_limit", ab.node_limit},
        {"move_time_ms", options.move_time ? Json(options.move_time->count()) : Json(nullptr)},
        {"neural_selection", "most_visited"},
        {"root_noise_fraction", 0},
        {"mcts",
         {{"exploration", search.uct_exploration},
          {"simulations", search.simulation_limit},
          {"seed", search.seed},
          {"endgame_empties", search.endgame_empties},
          {"classical_rollout",
           search.rollout == RolloutStrategy::capture_gain ? "capture_gain" : "uniform_random"}}},
        {"alpha_beta",
         {{"depth", ab.max_depth},
          {"endgame_empties", ab.endgame_empties},
          {"table_bytes", ab.table_bytes},
          {"material_weight", 1},
          {"vulnerability_weight", 1}}}};
    return Json{{"format", "pretahovana-candidate-evaluation-v1"},
                {"settings", std::move(settings)},
                {"openings", std::move(boards)},
                {"candidate", std::move(candidate.identity)},
                {"champion", std::move(champion.identity)},
                {"matches", std::move(matches)}};
}

} // namespace pretahovana::neural
