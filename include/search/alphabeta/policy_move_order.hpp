#pragma once

#include <neural/inference/policy_value_predictor.hpp>

#include <algorithm>
#include <bit>
#include <cmath>

namespace pretahovana::detail {

// Build groups in ascending priority: alpha-beta consumes them from the back.
// Only rank holes still to be searched after trying the cached and PV moves.
template <class Geometry>
bool policy_move_groups(const Board<Geometry>& board, Side side,
                        const PolicyValuePredictor<Geometry>& predictor,
                        const typename PolicyValuePredictor<Geometry>::ShouldStop& expired,
                        Bitboard remaining, std::vector<Bitboard>& groups) {
    const auto legal = board.legal_moves();
    if (std::popcount(remaining) < 2)
        return false;

    std::optional<PolicyValuePrediction<Geometry>> prediction;
    try {
        prediction = predictor.predict({board, side}, expired);
    } catch (const std::exception&) {
        return false;
    }
    if (!prediction)
        return false;

    const auto& priors = prediction->priors;
    double mass = 0;
    groups.clear();
    for (auto holes = legal; holes; holes &= holes - 1) {
        const auto hole = std::countr_zero(holes);
        const double probability = priors[hole];
        if (!std::isfinite(probability) || probability < 0 || probability > 1)
            return false;
        mass += probability;
        const Bitboard bit = Bitboard{1} << hole;
        if (remaining & bit)
            groups.push_back(bit);
    }
    if (std::abs(mass - 1.0) > 1e-6)
        return false;

    std::sort(groups.begin(), groups.end(), [&](Bitboard a, Bitboard b) {
        const auto left = priors[std::countr_zero(a)];
        const auto right = priors[std::countr_zero(b)];
        return left == right ? a > b : left < right;
    });
    return true;
}

} // namespace pretahovana::detail
