#include <training/self_play/sample_visit_move.hpp>

#include <gtest/gtest.h>

#include <limits>

namespace pretahovana::training {
namespace {

using Geometry = HexGeometry<1>;
const auto board = Board<Geometry>::from_stones(1, 2).value();

TEST(TemperatureSamplingTest, ZeroSelectsLowestVisitedMaximumWithoutAdvancingSeed) {
    MctsPolicyTarget<Geometry> target;
    target.simulations = 2;
    target.probabilities[5] = target.probabilities[6] = 0.5;
    std::mt19937 rng(31);
    const auto original = rng;
    EXPECT_EQ(sample_visit_move(board, target, 0, rng), Move{5});
    EXPECT_EQ(rng, original);
}

TEST(TemperatureSamplingTest, TransformsVisitRatiosAndSamplesOnlyVisitedLegalHoles) {
    MctsPolicyTarget<Geometry> target;
    target.simulations = 4;
    target.probabilities[2] = 0.25;
    target.probabilities[6] = 0.75;
    target.probabilities[0] = 1.0; // Even a stale weight on an occupied hole must be ignored.
    for (double temperature : {0.5, 1.0, 2.0}) {
        std::mt19937 rng(42), repeat(42);
        int preferred = 0;
        constexpr int draws = 4000;
        for (int i = 0; i < draws; ++i) {
            const auto move = sample_visit_move(board, target, temperature, rng);
            ASSERT_TRUE(move == Move{2} || move == Move{6});
            ASSERT_EQ(move, sample_visit_move(board, target, temperature, repeat));
            preferred += move == Move{6};
        }
        // Visit odds are 3:1. Temperature T changes them to 3^(1/T):1.
        const double odds = std::pow(3.0, 1.0 / temperature);
        EXPECT_NEAR(static_cast<double>(preferred) / draws, odds / (1.0 + odds), 0.035);
    }
}

TEST(TemperatureSamplingTest, HandlesTinyTemperaturesAndEmptyTargets) {
    std::mt19937 rng(19);
    MctsPolicyTarget<Geometry> target;
    EXPECT_FALSE(sample_visit_move(board, target, 1.0, rng));
    target.simulations = 3;
    target.probabilities[2] = 1.0 / 3;
    target.probabilities[6] = 2.0 / 3;
    EXPECT_EQ(sample_visit_move(board, target, std::numeric_limits<double>::min(), rng), Move{6});
    const auto full = Board<Geometry>::from_stones(Geometry::valid_cell_mask, 0).value();
    EXPECT_FALSE(sample_visit_move(full, target, 1.0, rng));
    for (double invalid :
         {-1.0, std::numeric_limits<double>::infinity(), std::numeric_limits<double>::quiet_NaN()})
        EXPECT_THROW(sample_visit_move(board, target, invalid, rng), std::invalid_argument);
}

TEST(TemperatureSamplingTest, SwitchesAtTheConfiguredAbsolutePly) {
    TemperatureSchedule schedule{.initial = 1.5, .greedy_from_ply = 12};
    EXPECT_EQ(schedule.at(4), 1.5);
    EXPECT_EQ(schedule.at(11), 1.5);
    EXPECT_EQ(schedule.at(12), 0.0);
    EXPECT_EQ(schedule.at(13), 0.0);
    EXPECT_EQ(TemperatureSchedule{}.at(20), 1.0);
}

} // namespace
} // namespace pretahovana::training
