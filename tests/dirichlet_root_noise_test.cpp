#include <core/move_probabilities.hpp>
#include <search/mcts/dirichlet_root_noise.hpp>

#include <gtest/gtest.h>

namespace pretahovana {
namespace {
using Geometry = HexGeometry<1>;
using Priors = std::array<double, Geometry::board_size>;

TEST(DirichletRootNoiseTest, RejectsInvalidParameters) {
    for (double alpha : {0.0, -1.0, std::numeric_limits<double>::infinity()}) {
        EXPECT_THROW((DirichletRootNoise{.alpha = alpha}).validate(), std::invalid_argument);
    }
    for (double fraction : {-0.1, 1.1, std::numeric_limits<double>::quiet_NaN()}) {
        EXPECT_THROW((DirichletRootNoise{.fraction = fraction}).validate(), std::invalid_argument);
    }
}

TEST(DirichletRootNoiseTest, DisabledOrForcedMovePreservesPriorsAndGenerator) {
    const Priors priors{0, 0, 0, 0, 0, 0, 1};
    std::mt19937 rng(31);
    const auto initial = rng;
    EXPECT_EQ(DirichletRootNoise{}.mix(Board<Geometry>{}, priors, rng), priors);
    const auto forced = Board<Geometry>::from_stones(0b0111111, 0).value();
    EXPECT_EQ((DirichletRootNoise{.fraction = 1}).mix(forced, priors, rng), priors);
    EXPECT_EQ(rng, initial);
}

TEST(DirichletRootNoiseTest, SeededFractionMixesOnlyLegalMoves) {
    const auto board = Board<Geometry>::from_stones(0b0010101, 0).value();
    const Priors priors{0, 0, 0, 0.8, 0, 0.2, 0};
    for (double alpha : {1e-300, 0.3, 1.0, 10.0, 1e300}) {
        SCOPED_TRACE(alpha);
        std::mt19937 rng(31), replay(31);
        const auto noise = DirichletRootNoise{alpha, 1}.mix(board, priors, rng);
        const auto mixed = DirichletRootNoise{alpha, 0.25}.mix(board, priors, replay);
        EXPECT_NO_THROW(validate_move_probabilities(board, noise));
        EXPECT_NO_THROW(validate_move_probabilities(board, mixed));
        for (std::size_t hole = 0; hole < priors.size(); ++hole) {
            EXPECT_NEAR(mixed[hole], 0.75 * priors[hole] + 0.25 * noise[hole], 1e-15);
        }
    }
}

} // namespace
} // namespace pretahovana
