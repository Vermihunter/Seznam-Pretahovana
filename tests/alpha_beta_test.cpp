#include <core/alpha_beta.hpp>
#include <core/depth_limited_negamax.hpp>
#include <core/material_evaluator.hpp>
#include <gtest/gtest.h>

namespace pretahovana {
namespace {
using Geometry = HexGeometry<1>;
using SmallBoard = Board<Geometry>;

TEST(AlphaBetaTest, FullWindowMatchesReferenceScoreAndFirstOptimalMove) {
    const auto endgame = SmallBoard::from_stones(3, 24).value();
    const auto full = SmallBoard::from_stones(3, Geometry::valid_cell_mask ^ 3).value();
    const MaterialEvaluator<Geometry> evaluator;
    for (const auto& board : {SmallBoard{}, endgame, full}) {
        for (Side side : {Side::first, Side::second}) {
            for (int depth = 0; depth <= Geometry::board_size; ++depth) {
                const auto reference = depth_limited_negamax(board, side, depth, evaluator);
                const auto result = alpha_beta_negamax(board, side, depth, evaluator);
                EXPECT_EQ(result.score, reference.score);
                EXPECT_EQ(result.move, reference.move);
                EXPECT_EQ(result.bound, ScoreBound::exact);
            }
        }
    }
}

TEST(AlphaBetaTest, NarrowWindowsBoundTheFullDepthScore) {
    const auto board = SmallBoard::from_stones(3, 24).value();
    const MaterialEvaluator<Geometry> evaluator;
    const int exact = exhaustive_negamax(board, Side::first).score;
    for (int alpha = -8; alpha <= 7; ++alpha) {
        const int beta = alpha + 1;
        const auto result = alpha_beta_negamax(board, Side::first, 3, evaluator, alpha, beta);
        if (exact <= alpha) {
            EXPECT_EQ(result.bound, ScoreBound::upper);
            EXPECT_GE(result.score, exact);
            EXPECT_LE(result.score, alpha);
        } else {
            EXPECT_EQ(result.bound, ScoreBound::lower);
            EXPECT_LE(result.score, exact);
            EXPECT_GE(result.score, beta);
        }
    }
}

TEST(AlphaBetaTest, PrunesNodesFromCompetitionOpeningSearch) {
    // Four occupied holes leave 33 choices at the root and 32 replies per move.
    const auto board = Board<>::from_stones(3, 24).value();
    const MaterialEvaluator<> evaluator;
    const auto reference = depth_limited_negamax(board, Side::first, 2, evaluator);
    const auto result = alpha_beta_negamax(board, Side::first, 2, evaluator);
    EXPECT_EQ(result.score, reference.score);
    EXPECT_EQ(result.move, reference.move);
    EXPECT_GE(result.nodes_visited, 1u + 33u);
    EXPECT_LT(result.nodes_visited, 1u + 33u + 33u * 32u);
}

TEST(AlphaBetaTest, RejectsInvalidDepthOrWindow) {
    const MaterialEvaluator<Geometry> evaluator;
    EXPECT_THROW(alpha_beta_negamax(SmallBoard{}, Side::first, -1, evaluator), std::invalid_argument);
    EXPECT_THROW(alpha_beta_negamax(SmallBoard{}, Side::first, 1, evaluator, 3, 3), std::invalid_argument);
}

} // namespace
} // namespace pretahovana
