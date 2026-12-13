#include <cli/common/command_output.hpp>
#include <cli/offline/offline_players.hpp>
#include <cli/offline/offline_report.hpp>
#include <cli/runners.hpp>
#include <core/board/board_render.hpp>
#include <core/game/opening.hpp>
#include <tournament/local_game.hpp>

#include <iostream>

namespace {
using namespace pretahovana;

std::string_view player_label(std::string_view type) {
    if (type == "random")
        return "RandomPlayer";
    if (type == "greedy")
        return "GreedyPlayer";
    if (type == "llm")
        return "LLMPlayer";
    return type;
}

void usage(std::ostream& out) {
    out << "local-game" << cli::offline_player_help << " [--output FILE]" << cli::llm_help << '\n';
}

void print_llm_summary(const GameResult<CompetitionGeometry>& game, Side side,
                       const TournamentPlayerConfig& seat) {
    if (!seat.llm)
        return;
    LlmStatistics stats;
    for (const auto& turn : game.history) {
        if (turn.mover == side && turn.llm)
            stats.record(*turn.llm);
    }
    if (game.timed_out_by == side && game.timeout_llm)
        stats.record(*game.timeout_llm, true);
    std::cout << (side == Side::first ? "First" : "Second") << " (" << seat.llm->provider << '/'
              << seat.llm->model.name << "): " << stats.model_moves << '/' << stats.moves()
              << " model moves, " << stats.fallback_moves << " fallbacks, "
              << stats.invalid_responses << " invalid responses, " << stats.deadlines
              << " deadlines\n";
}
} // namespace

// Run the local-game command and report its exit status.
int pretahovana::apps::run_local_game(int argc, char** argv) {
    if (pretahovana::cli::help_requested(argc, argv)) {
        usage(std::cout);
        return 0;
    }
    try {
        cli::OfflinePlayerOptions options;
        std::optional<std::filesystem::path> output;
        cli::read_options(argc, argv, [&](std::string_view key, std::string_view value) {
            if (key == "--output")
                output = value;
            else if (!options.parse(key, value))
                throw std::invalid_argument("Unknown option: " + std::string(key));
        });
        constexpr std::uint32_t player_seed = 17;
        constexpr std::uint32_t opening_seed = 42;
        const auto [a, b] = cli::prepare_offline_players(options, player_seed);
        auto first = a.make(player_seed);
        auto second = b.make(player_seed);
        const auto game = run_game(*first, *second, generate_opening(opening_seed).board);
        if (game.illegal_move_by) {
            std::cerr << player_label(*game.illegal_move_by == Side::first ? options.a.type
                                                                           : options.b.type)
                      << " returned an illegal move.\n";
            return 1;
        }
        std::cout << render_board(game.board, Side::first) << player_label(options.a.type)
                  << " (first, x): " << game.awarded_stones(Side::first) << '\n'
                  << player_label(options.b.type)
                  << " (second, o): " << game.awarded_stones(Side::second) << '\n';
        print_llm_summary(game, Side::first, a.config);
        print_llm_summary(game, Side::second, b.config);
        if (output) {
            const TournamentConfig config{opening_seed, a.config, b.config};
            cli::write_report(*output, export_tournament<CompetitionGeometry>(config, {game}));
        }
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        usage(std::cerr);
        return 1;
    }
    return 0;
}
