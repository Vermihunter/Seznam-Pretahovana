#include "board_view.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <string>
#include <vector>

namespace pretahovana::replay {
namespace {
constexpr double row_spacing = std::numbers::sqrt3 / 2;
constexpr double radius = 0.55;

void draw_cell(const Cairo::RefPtr<Cairo::Context>& cr, double x, double y, double pitch, int hole,
               const Frame& frame) {
    for (int corner = 0; corner < 6; ++corner) {
        const double angle = corner * std::numbers::pi / 3;
        cr->line_to(x + pitch * radius * std::sin(angle), y - pitch * radius * std::cos(angle));
    }
    cr->close_path();
    const auto bit = Bitboard{1} << hole;
    // Match the first and second player colours in the board-analysis diagrams.
    if (frame.board.first_stones() & bit)
        cr->set_source_rgb(167. / 255, 216. / 255, 237. / 255);
    else if (frame.board.second_stones() & bit)
        cr->set_source_rgb(249. / 255, 216. / 255, 149. / 255);
    else
        cr->set_source_rgb(1, 1, 1);
    cr->fill_preserve();
    cr->set_source_rgb(148. / 255, 163. / 255, 184. / 255);
    cr->stroke();

    if (frame.placement) {
        const auto& move = *frame.placement;
        const bool placed = move.hole == hole;
        if (placed || std::ranges::find(move.flipped, hole) != move.flipped.end()) {
            cr->save();
            const double ring = pitch * 0.37;
            cr->set_line_width(pitch * 0.055);
            if (placed) {
                cr->set_source_rgb(0.02, 0.32, 0.28);
            } else {
                cr->set_source_rgb(0.39, 0.16, 0.56);
                // Fit eight complete dashes around the ring at every zoom level.
                const double segment = 2 * std::numbers::pi * ring / 8;
                cr->set_dash(std::vector<double>{segment * 0.65, segment * 0.35}, 0);
            }
            cr->arc(x, y, ring, 0, 2 * std::numbers::pi);
            cr->stroke();
            cr->restore();
        }
    }

    const auto label = std::to_string(hole);
    Cairo::TextExtents bounds{};
    cr->get_text_extents(label, bounds);
    cr->set_source_rgb(21. / 255, 43. / 255, 64. / 255);
    cr->move_to(x - bounds.x_bearing - bounds.width / 2, y - bounds.y_bearing - bounds.height / 2);
    cr->show_text(label);
    cr->begin_new_path();
}
}

void draw_board(const Cairo::RefPtr<Cairo::Context>& cr, const Frame& frame, int width,
                int height) {
    if (width <= 0 || height <= 0)
        return;
    constexpr int rows = 2 * CompetitionGeometry::to_axial(board_size - 1)->r + 1;
    // Leave room for the pointy ends of the top and bottom hexagons and their outlines.
    const double pitch =
        std::min(width / (rows + 0.1), height / ((rows - 1) * row_spacing + 2 * radius + 0.1));
    cr->save();
    cr->begin_new_path();
    cr->set_line_width(std::max(1., pitch * 0.016));
    cr->set_line_join(Cairo::LINE_JOIN_ROUND);
    cr->select_font_face("Sans", Cairo::FONT_SLANT_NORMAL, Cairo::FONT_WEIGHT_BOLD);
    cr->set_font_size(pitch * 0.30);
    for (int hole = 0; hole < board_size; ++hole) {
        const auto [q, r] = *CompetitionGeometry::to_axial(hole);
        draw_cell(cr, width / 2. + pitch * (q + r / 2.), height / 2. + pitch * row_spacing * r,
                  pitch, hole, frame);
    }
    cr->restore();
}
}
