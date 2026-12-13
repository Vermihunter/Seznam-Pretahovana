#include <search/mcts/mcts_options.hpp>

#include <gtest/gtest.h>

#include <limits>

namespace pretahovana {

TEST(MctsOptionsTest, RejectsInvalidExplorationAndSimulationLimits) {
    MctsOptions options{.uct_exploration = 0.5,
                        .simulation_limit = 10,
                        .seed = 0,
                        .rollout = RolloutStrategy::uniform_random};
    for (double invalid : {-1.0, std::numeric_limits<double>::infinity(),
                           std::numeric_limits<double>::quiet_NaN()}) {
        options.uct_exploration = invalid;
        EXPECT_THROW(options.budget_for({}), std::invalid_argument);
    }
    options.uct_exploration = 0.0;
    options.simulation_limit = 1;
    EXPECT_NO_THROW(options.budget_for({}));
    for (int invalid : {0, -1}) {
        options.simulation_limit = invalid;
        EXPECT_THROW(options.budget_for({}), std::invalid_argument);
    }
}

TEST(MctsOptionsTest, HonorsTheFirstLimitReachedIncludingTheExactDeadline) {
    using Clock = std::chrono::steady_clock;
    const auto deadline = Clock::time_point{} + std::chrono::seconds{1};
    const auto before = deadline - Clock::duration{1};
    const MctsOptions options{.uct_exploration = 0,
                              .simulation_limit = 3,
                              .seed = 7,
                              .rollout = RolloutStrategy::uniform_random};
    const auto budget = options.budget_for({.deadline = deadline, .node_limit = 7});

    EXPECT_TRUE(budget.can_start_simulation(2, 6, before));
    EXPECT_FALSE(budget.can_start_simulation(3, 6, before));
    EXPECT_FALSE(budget.can_start_simulation(2, 7, before));
    EXPECT_FALSE(budget.can_start_simulation(2, 6, deadline));
    EXPECT_FALSE(options.budget_for({.node_limit = 0}).can_start_simulation(0, 0, before));
}

} // namespace pretahovana
