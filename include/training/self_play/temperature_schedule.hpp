#pragma once

#include <cmath>
#include <optional>
#include <stdexcept>

namespace pretahovana::training {

inline void validate_temperature(double temperature) {
    if (!std::isfinite(temperature) || temperature < 0)
        throw std::invalid_argument("Move temperature must be finite and nonnegative");
}

// Ply counts stones already placed, including the opening. The cutoff is inclusive.
struct TemperatureSchedule {
    double initial = 1.0;
    std::optional<unsigned> greedy_from_ply;

    double at(unsigned ply) const {
        return greedy_from_ply && ply >= *greedy_from_ply ? 0.0 : initial;
    }
};

} // namespace pretahovana::training
