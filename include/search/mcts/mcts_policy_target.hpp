#pragma once

#include <core/geometry/geometry.hpp>

#include <array>
#include <cstdint>

namespace pretahovana {

// Distribution over board holes and the number of completed child visits that produced it.
template <class Geometry = CompetitionGeometry>
struct MctsPolicyTarget {
    std::array<double, Geometry::board_size> probabilities{};
    std::uint64_t simulations{};
};

} // namespace pretahovana
