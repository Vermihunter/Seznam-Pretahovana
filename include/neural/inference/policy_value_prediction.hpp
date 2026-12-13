#pragma once

#include <core/geometry/geometry.hpp>

#include <array>

namespace pretahovana {

// Priors are indexed by hole. The value is the normalized margin for the side to move.
template <class Geometry = CompetitionGeometry>
struct PolicyValuePrediction {
    std::array<double, Geometry::board_size> priors{};
    double value{};
};

} // namespace pretahovana
