#pragma once

#include <core/board/board.hpp>
#include <search/mcts/mcts_policy_target.hpp>
#include <training/self_play/temperature_schedule.hpp>

#include <bit>
#include <random>
#include <vector>

namespace pretahovana::training {

// Draw a legal move with weight proportional to visits^(1/T). Normalized visits give
// the same distribution. At T=0, pick the lowest-index maximum without touching the RNG.
template <class Geometry>
std::optional<Move> sample_visit_move(const Board<Geometry>& board,
                                      const MctsPolicyTarget<Geometry>& target, double temperature,
                                      std::mt19937& rng) {
    validate_temperature(temperature);
    if (!target.simulations)
        return std::nullopt;

    const Bitboard legal = board.legal_moves();
    std::optional<Move> best;
    double maximum = 0;
    for (auto holes = legal; holes; holes &= holes - 1) {
        const auto hole = static_cast<std::uint8_t>(std::countr_zero(holes));
        if (target.probabilities[hole] > maximum) {
            maximum = target.probabilities[hole];
            best = Move{hole};
        }
    }
    if (!best || temperature == 0)
        return best;

    std::vector<Move> moves;
    std::vector<double> weights;
    for (auto holes = legal; holes; holes &= holes - 1) {
        const auto hole = static_cast<std::uint8_t>(std::countr_zero(holes));
        const double probability = target.probabilities[hole];
        if (probability <= 0)
            continue;
        // Scale by the maximum before applying temperature so the largest weight stays one.
        const double weight = temperature == 1
                                  ? probability
                                  : std::exp(std::log(probability / maximum) / temperature);
        if (weight > 0) {
            moves.push_back(Move{hole});
            weights.push_back(weight);
        }
    }
    std::discrete_distribution<std::size_t> draw(weights.begin(), weights.end());
    return moves[draw(rng)];
}

} // namespace pretahovana::training
