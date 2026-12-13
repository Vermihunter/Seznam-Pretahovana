#include <core/board/board_text.hpp>
#include <protocol/position.hpp>

#include <bit>
#include <stdexcept>

namespace pretahovana::protocol {
namespace {

using EngineSide = pretahovana::Side;

std::optional<EngineSide> side_to_move(const Game& game, const Board<>& board,
                                       EngineSide client_side) {
    if (game.status != GameStatus::playing) {
        if (game.to_move) {
            throw std::invalid_argument("Finished game still has a player to move");
        }
        // A timeout can end the game before the board is full.
        if (game.status != GameStatus::lost_on_time && !board.is_terminal()) {
            throw std::invalid_argument("Finished game has empty holes");
        }
        return std::nullopt;
    }

    const auto expected_side = game.ply % 2 == 0 ? EngineSide::first : EngineSide::second;
    if (game.to_move != ToMove::you || client_side != expected_side || board.is_terminal()) {
        throw std::invalid_argument("Invalid turn for a playing game");
    }
    return client_side;
}

Bitboard legal_move_mask(const std::vector<int>& holes) {
    Bitboard mask = 0;
    for (int hole : holes) {
        if (hole < 0 || hole >= board_size) {
            throw std::invalid_argument("Legal hole out of range");
        }
        const Bitboard bit = Bitboard{1} << hole;
        if (mask & bit) {
            throw std::invalid_argument("Duplicate legal hole");
        }
        mask |= bit;
    }
    return mask;
}

} // namespace

Position to_position(const Game& game) {
    const auto client_side = game.you_are == Side::first ? EngineSide::first : EngineSide::second;
    const auto board = decode_board(game.board, client_side);
    if (!board) {
        throw std::invalid_argument("Invalid board size or stone character");
    }
    if (game.ply != std::popcount(board->occupancy())) {
        throw std::invalid_argument("Game ply disagrees with board occupancy");
    }

    const auto turn = side_to_move(game, *board, client_side);
    const Bitboard expected_moves = turn ? board->legal_moves() : 0;
    if (legal_move_mask(game.legal_moves) != expected_moves) {
        throw std::invalid_argument("Legal moves disagree with the game position");
    }
    return {*board, client_side, turn, game.ply};
}

} // namespace pretahovana::protocol
