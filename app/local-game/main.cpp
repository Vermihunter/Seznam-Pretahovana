#include <core/board_render.hpp>
#include <core/greedy_player.hpp>
#include <core/local_game.hpp>
#include <core/opening.hpp>

#include <iostream>

int main() {
    using namespace pretahovana;
    const auto opening = generate_opening(42);
    RandomPlayer<> first(17);
    GreedyPlayer<> second;
    const auto game = run_game(first, second, opening.board);
    if (game.illegal_move_by) {
        std::cerr << (*game.illegal_move_by == Side::first ? "RandomPlayer" : "GreedyPlayer")
                  << " returned an illegal move.\n";
        return 1;
    }
    std::cout << render_board(game.board, Side::first)
              << "RandomPlayer (first, x): " << game.board.stone_count(Side::first) << '\n'
              << "GreedyPlayer (second, o): " << game.board.stone_count(Side::second) << '\n';
}
