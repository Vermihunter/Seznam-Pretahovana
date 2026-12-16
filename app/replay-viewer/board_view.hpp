#pragma once
#include <core/board/board.hpp>

#include <cairomm/context.h>

namespace pretahovana::replay {
void draw_board(const Cairo::RefPtr<Cairo::Context>& context, const Board<>& board, int width,
                int height);
}
