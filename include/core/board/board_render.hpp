#pragma once

#include <core/board/board_text.hpp>

#include <cstdlib>
#include <string>

namespace pretahovana {

// Format one hex row per line with a trailing newline, ready to print.
template <int Radius>
std::string render_board(const Board<HexGeometry<Radius>>& board, Side perspective) {
    const auto cells = encode_board(board, perspective);
    std::string picture;
    int hole = 0;
    for (int row = -Radius; row <= Radius; ++row) {
        const int indent = std::abs(row);
        const int width = 2 * Radius + 1 - indent;
        picture.append(indent, ' ');
        for (int column = 0; column < width; ++column) {
            if (column > 0) {
                picture += ' ';
            }
            picture += cells[hole++];
        }
        picture += '\n';
    }
    return picture;
}

} // namespace pretahovana
