#include <evaluation/material_evaluator.hpp>
#include <search/alphabeta/depth_limited_negamax.hpp>

#include <gtest/gtest.h>

namespace pretahovana {
namespace {
using Geometry = HexGeometry<1>;
using SmallBoard = Board<Geometry>;

// A fixed estimate distinguishes a cutoff from scoring the board by material.
class FixedEvaluator final : public IEvaluator<Geometry> {
    int estimate_for_first(const SmallBoard&) const override {
        return 2;
    }
};

TEST(DepthLimitedNegamaxTest, ZeroDepthUsesTheEvaluatorFromTheRequestedSide) {
    const auto result = depth_limited_negamax(SmallBoard{}, Side::second, 0, FixedEvaluator{});
    EXPECT_EQ(result.score, -2);
    EXPECT_FALSE(result.move);
}

TEST(DepthLimitedNegamaxTest, SearchesOneMoveAndBreaksTiesByHoleIndex) {
    const auto board = SmallBoard::from_stones(1, 0).value();
    const auto result = depth_limited_negamax(board, Side::first, 1, FixedEvaluator{});
    EXPECT_EQ(result.score, 2);
    EXPECT_EQ(result.move, Move{1});
}

TEST(DepthLimitedNegamaxTest, ScoresTerminalBoardExactlyEvenAtZeroDepth) {
    const auto board = SmallBoard::from_stones(Geometry::valid_cell_mask, 0).value();
    const auto result = depth_limited_negamax(board, Side::second, 0, FixedEvaluator{});
    EXPECT_EQ(result.score, -Geometry::board_size);
    EXPECT_FALSE(result.move);
}

TEST(DepthLimitedNegamaxTest, MatchesTheExhaustiveSolverWhenDepthCoversAllMoves) {
    const SmallBoard board;
    const MaterialEvaluator<Geometry> evaluator;
    for (Side side : {Side::first, Side::second}) {
        const auto exact = exhaustive_negamax(board, side);
        for (int depth : {Geometry::board_size, Geometry::board_size + 1}) {
            const auto limited = depth_limited_negamax(board, side, depth, evaluator);
            EXPECT_EQ(limited.score, exact.score);
            EXPECT_EQ(limited.move, exact.move);
        }
    }
}

TEST(DepthLimitedNegamaxTest, RejectsNegativeDepth) {
    EXPECT_THROW(depth_limited_negamax(SmallBoard{}, Side::first, -1, FixedEvaluator{}),
                 std::invalid_argument);
}
} // namespace
} // namespace pretahovana
