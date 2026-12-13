// One local match per process so peak RSS belongs to a single configuration.
#include "../common/evaluation_match.hpp"
#include <config/mcts_config.hpp>
#include <core/board/board_text.hpp>
#include <evaluation/weighted_evaluator.hpp>
#include <players/classical/alpha_beta_player.hpp>
#include <players/classical/mcts_player.hpp>

#include <fstream>
#include <iostream>
#include <sys/resource.h>

namespace {
using namespace pretahovana;
using namespace pretahovana::benchmark;
using Json = nlohmann::json;
using Clock = std::chrono::steady_clock;

class MeasuredMcts final : public IPlayer<> {
public:
    MeasuredMcts(MctsOptions options, bool reuse) : player_(options), reuse_(reuse) {}
    void reset() override {
        player_.reset();
    }

    SearchResult choose_move(const Board<>& board, Side side, SearchLimits limits) override {
        const auto start = Clock::now();
        if (!reuse_)
            player_.reset();
        auto result = player_.choose_move(board, side, limits);
        thinking_time += Clock::now() - start;
        simulations += result.mcts.value().completed_simulations;
        return result;
    }

    std::uint64_t simulations{};
    std::chrono::duration<double> thinking_time{};

private:
    MctsPlayer<> player_;
    bool reuse_;
};

Json read_json(const char* path) {
    std::ifstream input(path);
    if (!input)
        throw std::runtime_error(std::string("Cannot open ") + path);
    return Json::parse(input);
}

Json run(const char* config_path, const char* positions_path) {
    const auto config = read_json(config_path);
    MeasuredMcts mcts(load_mcts_options(config_path), config.at("reuse").get<bool>());
    const AlphaBetaOptions search{.max_depth = 4, .table_bytes = 1024 * 1024, .endgame_empties = 0};
    AlphaBetaPlayer<CompetitionGeometry, WeightedEvaluator<>> opponent(
        search, WeightedEvaluator<>({.material = 1, .vulnerability = 1}));

    const auto fixtures = read_json(positions_path).at("games");
    const auto pairs = config.at("pairs").get<std::size_t>();
    const auto budget = std::chrono::milliseconds(config.at("move_ms").get<int>());
    if (pairs == 0 || pairs > fixtures.size() || budget.count() <= 0)
        throw std::invalid_argument("Invalid opening count or move budget");

    std::vector<GameResult<CompetitionGeometry>> games;
    Json seeds = Json::array();
    for (std::size_t i = 0; i < pairs; ++i) {
        const auto& fixture = fixtures.at(i);
        const auto& opening = fixture.at("positions").at("opening");
        if (opening.at("side") != "first")
            throw std::invalid_argument("Expected first to move");
        const auto board =
            decode_board(opening.at("board").get<std::string>(), Side::first).value();
        const unsigned seed = fixture.at("seed");
        seeds.push_back(seed);
        for (auto& game : play_opening_pair({seed, board, Side::first}, mcts, opponent, budget))
            games.push_back(std::move(game));
    }

    const auto stats = summarize_tournament(games);
    rusage usage{};
    if (getrusage(RUSAGE_SELF, &usage) != 0)
        throw std::runtime_error("Cannot measure peak RSS");
    return {{"config", config},
            {"seeds", seeds},
            {"games", games.size()},
            {"mcts", player_report(stats.a, pairs)},
            {"alpha_beta", player_report(stats.b, pairs)},
            {"mean_margin", mean_margin(stats, pairs)},
            {"selection_score", mean_margin(stats, pairs, board_size)},
            {"simulations", mcts.simulations},
            {"mcts_seconds", mcts.thinking_time.count()},
            {"simulations_per_second", mcts.simulations / mcts.thinking_time.count()},
            {"process_peak_rss_kib", usage.ru_maxrss}};
}
} // namespace

int main(int argc, char** argv) {
    try {
        if (argc != 3)
            throw std::invalid_argument("Usage: mcts_match config.json positions.json");
        std::cout << run(argv[1], argv[2]).dump() << '\n';
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
