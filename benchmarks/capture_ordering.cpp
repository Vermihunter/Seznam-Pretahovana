// Build with -O3 -std=c++23 and -I pointing to either revision's include directory.
#include <players/classical/random_player.hpp>
#include <search/alphabeta/alpha_beta.hpp>
#include <evaluation/material_evaluator.hpp>
#include <core/game/opening.hpp>

#include <iostream>

namespace {
using namespace pretahovana;

void measure(const Board<>& board, Side side, unsigned seed, int extra_plies) {
    constexpr int depth = 6;
    const auto result = alpha_beta_negamax(board, side, depth, MaterialEvaluator<>{});
    const std::chrono::duration<double, std::milli> elapsed = result.elapsed;
    std::cout << seed << ',' << extra_plies << ',' << depth << ',' << result.score << ','
              << int(result.move.value().hole) << ',' << result.nodes_visited << ','
              << elapsed.count() << '\n';
}
}

int main() {
    using namespace pretahovana;
    std::cout << "seed,extra_plies,depth,score,hole,nodes,ms\n";
    for (unsigned seed = 42; seed <= 46; ++seed) {
        auto board = generate_opening(seed).board;
        Side side = Side::first;
        measure(board, side, seed, 0);

        RandomPlayer<> player(seed);
        constexpr int extra_plies = 12;
        for (int ply = 0; ply < extra_plies; ++ply) {
            const Move move = player.choose_move(board, side, {}).move.value();
            side = board.play_unchecked(side, move);
        }
        measure(board, side, seed, extra_plies);
    }
}
