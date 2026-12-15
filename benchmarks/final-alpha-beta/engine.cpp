#include <core/board/board_text.hpp>
#include <players/classical/score_player.hpp>

#include <bit>
#include <chrono>
#include <iostream>
#include <string>

using namespace pretahovana;

// Keep one ScorePlayer alive per game, as in the tournament runner.
int main() {
    ScorePlayer player({.max_depth = board_size});
    std::string text;
    std::uint64_t nodes;
    int milliseconds;
    while (std::cin >> text >> nodes >> milliseconds) {
        auto board = decode_board(text, Side::first);
        if (!board || (!nodes && milliseconds <= 0))
            return 1;
        const int occupied = std::popcount(board->occupancy());
        if (occupied == 4 || occupied == 5)
            player.reset();
        const auto side = occupied % 2 ? Side::second : Side::first;
        SearchLimits limits;
        if (nodes)
            limits.node_limit = nodes;
        if (milliseconds)
            limits.deadline =
                std::chrono::steady_clock::now() + std::chrono::milliseconds(milliseconds);
        const auto result = player.choose_move(*board, side, limits);
        if (std::chrono::steady_clock::now() > limits.deadline) {
            std::cout << "timeout" << std::endl;
            continue;
        }
        if (!result.move || !board->play(side, *result.move) ||
            result.nodes_visited > limits.node_limit)
            return 2;
        std::cout << int(result.move->hole) << ' ' << encode_board(*board, Side::first)
                  << std::endl;
    }
}
