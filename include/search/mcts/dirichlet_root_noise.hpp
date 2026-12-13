#pragma once

#include <core/board/board.hpp>

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <limits>
#include <random>
#include <stdexcept>

namespace pretahovana {

// Self-play mixes a fresh Dirichlet draw with the model's legal priors at each search root.
struct DirichletRootNoise {
    double alpha{0.3}; // Smaller values concentrate exploration on fewer moves.
    double fraction{}; // Zero preserves the model's priors.

    void validate() const {
        if (!std::isfinite(alpha) || alpha <= 0)
            throw std::invalid_argument("Dirichlet alpha must be finite and positive");
        if (!std::isfinite(fraction) || fraction < 0 || fraction > 1) {
            throw std::invalid_argument("Root noise fraction must be in [0, 1]");
        }
    }

    template <class Geometry>
    std::array<double, Geometry::board_size>
    mix(const Board<Geometry>& board, const std::array<double, Geometry::board_size>& priors,
        std::mt19937& rng) const {
        validate();
        const auto legal = board.legal_moves();
        if (fraction == 0 || std::popcount(legal) <= 1)
            return priors;

        // A Dirichlet draw is a set of independent gamma draws divided by their sum.
        // For alpha < 1, use Gamma(alpha + 1) * U^(1/alpha) in scaled log space
        // so tiny alpha values cannot underflow every legal weight to zero.
        const double scale = std::min(alpha, 1.0);
        std::gamma_distribution<double> gamma(alpha < 1 ? alpha + 1 : alpha);
        std::uniform_real_distribution<double> uniform;
        std::array<double, Geometry::board_size> weights{};
        double maximum = -std::numeric_limits<double>::infinity();
        for (auto holes = legal; holes; holes &= holes - 1) {
            const auto hole = std::countr_zero(holes);
            double weight = scale * std::log(gamma(rng));
            if (alpha < 1)
                weight += std::log1p(-uniform(rng));
            weights[hole] = weight;
            maximum = std::max(maximum, weight);
        }

        double sum = 0;
        for (auto holes = legal; holes; holes &= holes - 1) {
            auto& weight = weights[std::countr_zero(holes)];
            weight = std::exp((weight - maximum) / scale);
            sum += weight;
        }
        for (auto holes = legal; holes; holes &= holes - 1) {
            const auto hole = std::countr_zero(holes);
            weights[hole] = std::lerp(priors[hole], weights[hole] / sum, fraction);
        }
        return weights;
    }
};

} // namespace pretahovana
