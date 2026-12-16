#pragma once
#include <core/board/board.hpp>

#include <optional>
#include <replay/game_history.hpp>
#include <vector>

namespace pretahovana::replay {
struct Frame {
    Board<> board;
    std::optional<protocol::Move> placement; // Empty for the opening.
    int first_count;
    int second_count;
};

// Reconstruct a validated history from load_history, checking each recorded capture.
std::vector<Frame> build_frames(const GameHistory& history);
} // namespace pretahovana::replay
