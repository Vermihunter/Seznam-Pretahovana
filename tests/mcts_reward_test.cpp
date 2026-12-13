#include <core/geometry/geometry.hpp>
#include <search/mcts/mcts_reward.hpp>

#include <gtest/gtest.h>

namespace pretahovana {
namespace {

TEST(MctsRewardTest, ScalesSignedMarginsByTheActualGeometry) {
    EXPECT_DOUBLE_EQ(mcts_reward<HexGeometry<1>>(3), 3.0 / 7.0);
    EXPECT_DOUBLE_EQ(mcts_reward<CompetitionGeometry>(3), 3.0 / 37.0);
    EXPECT_DOUBLE_EQ(mcts_reward<CompetitionGeometry>(-3), -3.0 / 37.0);
    EXPECT_DOUBLE_EQ(mcts_reward<HexGeometry<4>>(3), 3.0 / 61.0);
}

TEST(MctsRewardTest, MapsSweepsToEndpointsAndEqualScoresToZero) {
    EXPECT_DOUBLE_EQ(mcts_reward<HexGeometry<2>>(-19), -1.0);
    EXPECT_DOUBLE_EQ(mcts_reward<HexGeometry<2>>(19), 1.0);
    EXPECT_DOUBLE_EQ(mcts_reward<HexGeometry<2>>(0), 0.0);
}

TEST(MctsRewardTest, RejectsImpossibleStoneMargins) {
    EXPECT_THROW(mcts_reward<HexGeometry<1>>(-8), std::invalid_argument);
    EXPECT_THROW(mcts_reward<HexGeometry<1>>(8), std::invalid_argument);
}

} // namespace
} // namespace pretahovana
