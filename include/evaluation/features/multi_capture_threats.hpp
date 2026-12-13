#pragma once

#include <core/board/board.hpp>

#include <algorithm>
#include <bit>

namespace pretahovana {

// Immediate threats available to the player making the next placement.
struct MultiCaptureThreats {
    int largest_capture{};     // Most opponent stones flipped by one legal move.
    int multi_capture_moves{}; // Number of legal moves that flip at least two stones.
};

template <class Geometry>
constexpr MultiCaptureThreats multi_capture_threats(const Board<Geometry>& board, Side attacker) {
    MultiCaptureThreats result;
    for (Bitboard moves = board.capturing_moves(attacker); moves; moves &= moves - 1) {
        const Move move{static_cast<std::uint8_t>(std::countr_zero(moves))};
        const int flips = std::popcount(board.captures(attacker, move));
        result.largest_capture = std::max(result.largest_capture, flips);
        if (flips >= 2)
            ++result.multi_capture_moves;
    }
    return result;
}

} // namespace pretahovana
