#pragma once
#include <cairomm/context.h>
#include <replay/frames.hpp>

namespace pretahovana::replay {
void draw_board(const Cairo::RefPtr<Cairo::Context>& context, const Frame& frame, int width,
                int height);
}
