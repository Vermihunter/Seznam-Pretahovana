#include <search/mcts/uct_score.hpp>

#include <gtest/gtest.h>

#include <limits>

namespace pretahovana {
namespace {

MctsNode<> child_with(std::uint64_t visits, double value_sum) {
    MctsNode<> child(1, Board<>{}, Side::second);
    child.visits = visits;
    child.value_sum = value_sum;
    return child;
}

TEST(UctScoreTest, CombinesParentPerspectiveWithWeightedExploration) {
    const auto child = child_with(4, 2.0);
    // Parent mean is -0.5. At 16 parent visits, twice the exploration bonus is about 1.6651.
    EXPECT_NEAR(uct_score(16, child, 2.0), 1.1651092223153954, 1e-12);
}

TEST(UctScoreTest, GivesUnvisitedChildrenFirstPriorityEvenWithExplorationDisabled) {
    const auto unvisited = child_with(0, 0.0);
    EXPECT_EQ(uct_score(0, unvisited, 1.0), std::numeric_limits<double>::infinity());
    EXPECT_EQ(uct_score(12, unvisited, 0.0), std::numeric_limits<double>::infinity());
}

TEST(UctScoreTest, UsesOnlyParentPerspectiveWhenParentHasNoVisits) {
    const auto child = child_with(2, -1.5);
    EXPECT_DOUBLE_EQ(uct_score(0, child, 2.0), 0.75);
}

TEST(UctScoreTest, RewardsLessExploredChildrenWhenTheirMeansAreEqual) {
    const auto fewer = child_with(2, -1.0);
    const auto more = child_with(8, -4.0);
    EXPECT_GT(uct_score(16, fewer, 1.0), uct_score(16, more, 1.0));
    EXPECT_DOUBLE_EQ(uct_score(16, fewer, 0.0), 0.5);
    EXPECT_DOUBLE_EQ(uct_score(16, more, 0.0), 0.5);
}

} // namespace
} // namespace pretahovana
