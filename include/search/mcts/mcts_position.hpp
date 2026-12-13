#pragma once

#include <core/board/board.hpp>

namespace pretahovana {

// An evaluator can keep a copy of this position independently of the search tree.
template <class Geometry>
struct MctsPosition {
    Board<Geometry> board;
    Side to_move;
};

} // namespace pretahovana
