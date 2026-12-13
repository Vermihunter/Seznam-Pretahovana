#pragma once

#include <core/board/bitboard.hpp>

#include <algorithm>
#include <array>
#include <optional>

namespace pretahovana {

struct Axial {
    int q;
    int r;
    bool operator==(const Axial&) const = default;
};

template <int Radius>
struct HexGeometry {
    static_assert(Radius >= 1 && Radius <= 4, "64-bit hex boards support radii 1 through 4");
    static constexpr int board_size = 1 + 3 * Radius * (Radius + 1);
    static constexpr Bitboard valid_cell_mask = (Bitboard{1} << board_size) - 1;

private:
    static constexpr int first_q(int r) {
        return std::max(-Radius, -Radius - r);
    }
    static constexpr int last_q(int r) {
        return std::min(Radius, Radius - r);
    }

    // Holes increase with r, then q. The final row offset is one past the last hole.
    static constexpr auto row_start = [] {
        std::array<int, 2 * Radius + 2> starts{};
        for (int r = -Radius; r <= Radius; ++r) {
            starts[r + Radius + 1] = starts[r + Radius] + last_q(r) - first_q(r) + 1;
        }
        return starts;
    }();

public:
    static constexpr std::optional<Axial> to_axial(int hole) {
        if (hole < 0 || hole >= board_size) {
            return std::nullopt;
        }
        const auto next = std::upper_bound(row_start.begin(), row_start.end(), hole);
        const int row = static_cast<int>(next - row_start.begin()) - 1;
        const int r = row - Radius;
        return Axial{first_q(r) + hole - row_start[row], r};
    }

    static constexpr std::optional<int> to_hole(Axial cell) {
        if (cell.r < -Radius || cell.r > Radius || cell.q < first_q(cell.r) ||
            cell.q > last_q(cell.r)) {
            return std::nullopt;
        }
        return row_start[cell.r + Radius] + cell.q - first_q(cell.r);
    }

    static constexpr auto neighbour_masks = [] {
        constexpr std::array<Axial, 6> directions{
            {{1, 0}, {0, 1}, {-1, 1}, {-1, 0}, {0, -1}, {1, -1}}};
        std::array<Bitboard, board_size> masks{};
        for (int hole = 0; hole < board_size; ++hole) {
            const Axial cell = *to_axial(hole);
            for (const Axial step : directions) {
                if (auto other = to_hole({cell.q + step.q, cell.r + step.r})) {
                    masks[hole] |= Bitboard{1} << *other;
                }
            }
        }
        return masks;
    }();
};

using CompetitionGeometry = HexGeometry<3>;

} // namespace pretahovana
