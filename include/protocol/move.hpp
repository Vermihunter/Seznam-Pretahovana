#pragma once

#include <optional>
#include <vector>

namespace pretahovana::protocol {

enum class MoveAuthor { opening, you, owl };
enum class Stone { x, o };

// Submits a move for the position identified by ply.
struct MoveRequest {
    int hole; // 0 through 36, in row order.
    int ply;  // Copied from the last game response.
};

// Records a played move and the holes it flipped.
struct Move {
    MoveAuthor by;
    Stone stone; // x belongs to the client even when you_are is second.

    int hole;
    std::vector<int> flipped;

    std::optional<int> ms; // Included for client moves.
};

} // namespace pretahovana::protocol
