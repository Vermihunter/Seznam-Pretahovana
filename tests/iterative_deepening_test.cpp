#include <core/iterative_deepening.hpp>
#include <core/material_evaluator.hpp>
#include <gtest/gtest.h>

namespace pretahovana {
namespace {
using Geometry = HexGeometry<1>;
using SmallBoard = Board<Geometry>;
const MaterialEvaluator<Geometry> material;

TEST(IterativeDeepeningTest, FallsBackBeforeAnyIterationCompletes) {
    const auto board = SmallBoard::from_stones(1, 2).value();
    for (const SearchLimits limits : {SearchLimits{.node_limit = 0}, SearchLimits{.node_limit = 2},
                                      SearchLimits{.deadline = std::chrono::steady_clock::now()}}) {
        const auto result = iterative_deepening(board, Side::first, material, limits);
        EXPECT_EQ(result.move, Move{2});
        EXPECT_FALSE(result.score);
        EXPECT_EQ(result.completed_depth, 0);
        EXPECT_LE(result.nodes_visited, limits.node_limit);
    }
}

TEST(IterativeDeepeningTest, InterruptedSecondIterationRetainsTheCompletedCapture) {
    // At depth one, playing 6 captures 4. The fallback would have been hole 0.
    const auto board = SmallBoard::from_stones(0b0001010, 0b0010000).value();
    const auto first = alpha_beta_negamax(board, Side::first, 1, material);
    ASSERT_EQ(first.move, Move{6});
    const auto budget = first.nodes_visited + 3;
    const auto result = iterative_deepening(board, Side::first, material, {.node_limit = budget});
    EXPECT_EQ(result.completed_depth, 1);
    EXPECT_EQ(result.score, first.score);
    EXPECT_EQ(result.move, first.move);
    EXPECT_EQ(result.nodes_visited, budget);
}

TEST(IterativeDeepeningTest, StopsAtTerminalDepthWithExactResultAndCumulativeStatistics) {
    const auto board = SmallBoard::from_stones(3, 24).value();
    const auto exact = exhaustive_negamax(board, Side::second);
    std::uint64_t nodes = 0, cutoffs = 0;
    for (int depth = 1; depth <= 3; ++depth) {
        const auto iteration = alpha_beta_negamax(board, Side::second, depth, material);
        nodes += iteration.nodes_visited;
        cutoffs += iteration.cutoffs;
    }
    const auto result = iterative_deepening(board, Side::second, material, {});
    EXPECT_EQ(result.move, exact.move);
    EXPECT_EQ(result.score, exact.score);
    EXPECT_EQ(result.completed_depth, 3);
    EXPECT_EQ(result.nodes_visited, nodes);
    EXPECT_EQ(result.cutoffs, cutoffs);
}

TEST(IterativeDeepeningTest, TerminalBoardHasAScoreAndNoMove) {
    const auto board = SmallBoard::from_stones(Geometry::valid_cell_mask, 0).value();
    const auto result = iterative_deepening(board, Side::second, material, {.node_limit = 0});
    EXPECT_FALSE(result.move);
    EXPECT_EQ(result.score, -Geometry::board_size);
    EXPECT_EQ(result.nodes_visited, 0u);
    EXPECT_EQ(result.completed_depth, 0);
}

} // namespace
} // namespace pretahovana
