#pragma once

#include <core/types.hpp>

#include <algorithm>
#include <array>
#include <optional>

namespace pretahovana {

struct Axial {
    int q;
    int r;
    bool operator==(const Axial&) const = default;
};

namespace detail {

// First hole in each row (r = -3 through 3), followed by the end sentinel.
inline constexpr std::array row_start{0, 4, 9, 15, 22, 28, 33, board_size};
inline constexpr int radius = 3;

constexpr int first_q(int r) {
    return std::max(-radius, -radius - r);
}

} // namespace detail

constexpr std::optional<Axial> to_axial(int hole) {
    if (hole < 0 || hole >= board_size) {
        return std::nullopt;
    }
    const auto next_row = std::upper_bound(detail::row_start.begin(), detail::row_start.end(), hole);
    const int row = static_cast<int>(next_row - detail::row_start.begin()) - 1;
    const int r = row - detail::radius;
    return Axial{detail::first_q(r) + hole - detail::row_start[row], r};
}

constexpr std::optional<int> to_hole(Axial cell) {
    if (cell.r < -detail::radius || cell.r > detail::radius) {
        return std::nullopt;
    }
    const int first = detail::first_q(cell.r);
    const int last = std::min(detail::radius, detail::radius - cell.r);
    if (cell.q < first || cell.q > last) {
        return std::nullopt;
    }
    return detail::row_start[cell.r + detail::radius] + cell.q - first;
}

} // namespace pretahovana
