#include <search/mcts/mcts_search.hpp>
#include <search/mcts/uniform_random_policy.hpp>

#include <gtest/gtest.h>

namespace pretahovana {
namespace {

using Geometry = HexGeometry<1>;
using Clock = std::chrono::steady_clock;
constexpr MctsOptions options{.uct_exploration = 1.0, .simulation_limit = 5};

TEST(MctsSearchTest, CountsOnlyCompletedSimulationsUpToTheCap) {
    // With only one legal move, later simulations revisit the same terminal child.
    const auto board = Board<Geometry>::from_stones(Geometry::valid_cell_mask ^ 4, 0).value();
    std::mt19937 rng(31);
    const auto result =
        run_mcts_search(board, Side::second, options, {}, rng, UniformRandomPolicy{rng});
    EXPECT_EQ(result.move, Move{2});
    EXPECT_EQ(result.visits[2], 5u);
}

TEST(MctsSearchTest, ReturnsFallbackAtDeadlineOrWithNoRoomForAChild) {
    const auto board = Board<Geometry>::from_stones(3, 0).value();
    const auto now = [] { return Clock::time_point{}; };
    for (const SearchLimits limits :
         {SearchLimits{.deadline = now()}, SearchLimits{.node_limit = 0},
          SearchLimits{.node_limit = 1}}) {
        std::mt19937 rng(31);
        const auto initial_rng = rng;
        const auto result = run_mcts_search(board, Side::first, options, limits, rng,
                                            UniformRandomPolicy{rng}, now);
        EXPECT_EQ(result.move, Move{2});
        EXPECT_FALSE(result.visit_distribution());
        EXPECT_EQ(rng, initial_rng);
    }
}

TEST(MctsSearchTest, CompletesTheSimulationThatUsesTheLastTreeNode) {
    const Board<Geometry> board;
    std::mt19937 rng(31);
    const auto result = run_mcts_search(board, Side::first, options, {.node_limit = 2}, rng,
                                        UniformRandomPolicy{rng});
    ASSERT_TRUE(result.move);
    ASSERT_EQ(result.visits[result.move->hole], 1u);
    const auto distribution = result.visit_distribution();
    ASSERT_TRUE(distribution);
    EXPECT_DOUBLE_EQ((*distribution)[result.move->hole], 1.0);
}

TEST(MctsSearchTest, DeadlineDuringSecondRolloutKeepsOnlyTheFirstRootVisit) {
    // Two vacancies leave one policy call per rollout. Expire during the second one.
    const auto board = Board<Geometry>::from_stones(Geometry::valid_cell_mask ^ 3, 0).value();
    const auto deadline = Clock::time_point{} + Clock::duration{1};
    Clock::time_point time{};
    int calls = 0;
    Move first_expansion{};
    auto pick = [&](const Board<Geometry>& position, Side) {
        const Move remaining{static_cast<std::uint8_t>(std::countr_zero(position.legal_moves()))};
        if (++calls == 1)
            first_expansion = Move{static_cast<std::uint8_t>(1 - remaining.hole)};
        else
            time = deadline;
        return remaining;
    };

    std::mt19937 rng(31);
    const auto result = run_mcts_search(board, Side::first, options, {.deadline = deadline}, rng,
                                        pick, [&] { return time; });
    EXPECT_EQ(calls, 2);
    EXPECT_EQ(result.completed_simulations, 1u);
    EXPECT_EQ(result.tree_nodes, 3u);
    EXPECT_EQ(result.max_depth, 1);
    EXPECT_EQ(result.move, first_expansion);
    EXPECT_EQ(result.visits[first_expansion.hole], 1u);
    EXPECT_EQ(result.visits[1 - first_expansion.hole], 0u);
}

TEST(MctsSearchTest, TerminalBoardReturnsNoMoveWithoutStartingASimulation) {
    const auto board = Board<Geometry>::from_stones(Geometry::valid_cell_mask, 0).value();
    std::mt19937 rng(31);
    const auto result =
        run_mcts_search(board, Side::second, options, {}, rng, UniformRandomPolicy{rng});
    EXPECT_FALSE(result.move);
    EXPECT_FALSE(result.visit_distribution());
}

} // namespace
} // namespace pretahovana
