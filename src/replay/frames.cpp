#include <replay/frames.hpp>
#include <stdexcept>
#include <string>

namespace pretahovana::replay {
namespace {
std::invalid_argument invalid_move(std::size_t index, const char* reason) {
    return std::invalid_argument("moves[" + std::to_string(index) + "]: " + reason);
}

Bitboard hole_bit(int hole, std::size_t index) {
    if (hole < 0 || hole >= board_size)
        throw invalid_move(index, "hole out of range");
    return Bitboard{1} << hole;
}
}

std::vector<Frame> build_frames(const GameHistory& history) {
    const bool client_first = history.you_are == protocol::Side::first;
    Bitboard first = 0, second = 0;
    for (std::size_t i = 0; i < history.opening.size(); ++i) {
        const auto& stone = history.opening[i];
        const auto bit = hole_bit(stone.hole, i);
        if ((first | second) & bit)
            throw invalid_move(i, "duplicate opening hole");
        const bool belongs_to_first = (stone.stone == protocol::Stone::x) == client_first;
        (belongs_to_first ? first : second) |= bit;
    }
    auto board = Board<>::from_stones(first, second).value();
    std::vector<Frame> frames;
    frames.reserve(history.moves.size() + 1);
    frames.push_back(
        {board, std::nullopt, board.stone_count(Side::first), board.stone_count(Side::second)});
    auto turn = Side::first;
    for (const auto& move : history.moves) {
        const auto index = history.opening.size() + frames.size() - 1;
        if (!(board.legal_moves() & hole_bit(move.hole, index)))
            throw invalid_move(index, "occupied hole");
        const Move placement{static_cast<std::uint8_t>(move.hole)};
        Bitboard flips = 0;
        for (int hole : move.flipped) {
            const auto bit = hole_bit(hole, index);
            if (flips & bit)
                throw invalid_move(index, "duplicate flipped hole");
            flips |= bit;
        }
        if (board.captures(turn, placement) != flips)
            throw invalid_move(index, "flipped holes disagree with board rules");
        turn = board.play_unchecked(turn, placement, flips);
        frames.push_back(
            {board, move, board.stone_count(Side::first), board.stone_count(Side::second)});
    }
    return frames;
}
}
