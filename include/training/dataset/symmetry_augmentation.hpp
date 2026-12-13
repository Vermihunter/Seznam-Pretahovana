#pragma once

#include <core/geometry/hex_symmetry.hpp>
#include <training/dataset/training_sample.hpp>

#include <random>

namespace pretahovana::training {

// Reorient both relative masks and the move targets together. The mover and outcome stay paired.
template <class Geometry>
TrainingSample<Geometry> transform_sample(const TrainingSample<Geometry>& sample,
                                          const HexSymmetry<Geometry>& symmetry) {
    auto result = sample;
    result.own = symmetry.transform(sample.own);
    result.opponent = symmetry.transform(sample.opponent);
    for (std::uint8_t hole = 0; hole < Geometry::board_size; ++hole) {
        const Move mapped = symmetry.transform(Move{hole});
        result.policy[mapped.hole] = sample.policy[hole];
    }
    return result;
}

// Draw one orientation uniformly per call. Keep the seeded generator across samples for reproducible training.
template <class Geometry, std::uniform_random_bit_generator Generator>
TrainingSample<Geometry> augment_sample(const TrainingSample<Geometry>& sample, Generator& rng) {
    const auto& symmetries = HexSymmetry<Geometry>::all();
    std::uniform_int_distribution<std::size_t> draw(0, symmetries.size() - 1);
    return transform_sample(sample, symmetries[draw(rng)]);
}

} // namespace pretahovana::training
