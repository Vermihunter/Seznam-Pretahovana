#include "../offline_players.hpp"
#include <core/board_render.hpp>
#include <core/local_game.hpp>
#include <core/opening.hpp>

#include <iostream>

namespace {
using namespace pretahovana;

std::string_view player_label(std::string_view type) {
    if (type == "random") return "RandomPlayer";
    if (type == "greedy") return "GreedyPlayer";
    if (type == "llm") return "LLMPlayer";
    return type;
}

void usage(std::ostream& out) {
    out << "local-game" << cli::offline_player_help << cli::llm_help << '\n';
}
} // namespace

int main(int argc, char** argv) {
    if (argc == 2 && std::string_view(argv[1]) == "--help") {
        usage(std::cout);
        return 0;
    }
    try {
        cli::OfflinePlayerOptions options;
        cli::read_options(argc, argv, [&](std::string_view key, std::string_view value) {
            if (!options.parse(key, value)) throw std::invalid_argument("Unknown option: " + std::string(key));
        });
        constexpr std::uint32_t player_seed = 17;
        const auto [a, b] = cli::prepare_offline_players(options, player_seed);
        auto first = a.make(player_seed);
        auto second = b.make(player_seed);
        const auto game = run_game(*first, *second, generate_opening(42).board);
        if (game.illegal_move_by) {
            std::cerr << player_label(*game.illegal_move_by == Side::first ? options.a.type : options.b.type)
                      << " returned an illegal move.\n";
            return 1;
        }
        std::cout << render_board(game.board, Side::first)
                  << player_label(options.a.type) << " (first, x): " << game.awarded_stones(Side::first) << '\n'
                  << player_label(options.b.type) << " (second, o): " << game.awarded_stones(Side::second) << '\n';
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        usage(std::cerr);
        return 1;
    }
}
