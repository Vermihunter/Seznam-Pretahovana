#pragma once

#include <core/board/board.hpp>

#include <optional>
#include <string>
#include <string_view>

namespace pretahovana {

// Encode in hole-index order: x belongs to the given side, o to its opponent, and . is empty.
template <class Geometry>
std::string encode_board(const Board<Geometry>& board, Side perspective) {
    const char first = perspective == Side::first ? 'x' : 'o';
    const char second = perspective == Side::first ? 'o' : 'x';
    std::string text(Geometry::board_size, '.');
    for (int hole = 0; hole < Geometry::board_size; ++hole) {
        const Bitboard bit = Bitboard{1} << hole;
        if (board.first_stones() & bit) {
            text[hole] = first;
        } else if (board.second_stones() & bit) {
            text[hole] = second;
        }
    }
    return text;
}

// Decode one character per hole. Reject any other length or alphabet.
template <class Geometry = CompetitionGeometry>
std::optional<Board<Geometry>> decode_board(std::string_view text, Side perspective) {
    if (text.size() != Geometry::board_size) {
        return std::nullopt;
    }
    Bitboard own = 0;
    Bitboard opponent = 0;
    for (int hole = 0; hole < Geometry::board_size; ++hole) {
        const Bitboard bit = Bitboard{1} << hole;
        switch (text[hole]) {
        case 'x':
            own |= bit;
            break;
        case 'o':
            opponent |= bit;
            break;
        case '.':
            break;
        default:
            return std::nullopt;
        }
    }
    return perspective == Side::first ? Board<Geometry>::from_stones(own, opponent)
                                      : Board<Geometry>::from_stones(opponent, own);
}

} // namespace pretahovana
