#include <cli/runners.hpp>
#include <core/board/board_render.hpp>

#include <iostream>

int pretahovana::apps::run_render_board(int argc, char** argv) {
    using namespace pretahovana;
    if (argc != 2) {
        std::cerr << "Usage: render-board <board-text>\n";
        return 1;
    }

    const auto board = decode_board(argv[1], Side::first);
    if (!board) {
        std::cerr << "Expected " << board_size << " cells using x, o, or .\n";
        return 1;
    }
    std::cout << render_board(*board, Side::first);
    return 0;
}
