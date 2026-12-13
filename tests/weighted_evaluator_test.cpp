#include <evaluation/weighted_evaluator.hpp>
#include <players/classical/alpha_beta_player.hpp>

#include <gtest/gtest.h>

#include <limits>

namespace pretahovana {
namespace {
using Small = HexGeometry<1>;

TEST(WeightedEvaluatorTest, DefaultMatchesMaterialOnEverySmallBoard) {
    const WeightedEvaluator<Small> evaluator;
    const MaterialEvaluator<Small> baseline;
    for (Bitboard first = 0; first <= Small::valid_cell_mask; ++first) {
        for (Bitboard second = 0; second <= Small::valid_cell_mask; ++second) {
            const auto board = Board<Small>::from_stones(first, second);
            if (!board)
                continue;
            for (const auto side : {Side::first, Side::second}) {
                ASSERT_EQ(evaluator.evaluate(*board, side), baseline.evaluate(*board, side));
            }
        }
    }
}

TEST(WeightedEvaluatorTest, ExplainsWeightedContributionsAndReversesPerspective) {
    // First has 5,6,7. Second has 11,12. First can flip both at 18.
    const auto board = Board<>::from_stones(0b11100000, Bitboard{3} << 11).value();
    const WeightedEvaluator<> evaluator({.material = 2,
                                         .permanent = 7,
                                         .vulnerability = 3,
                                         .capture_opportunities = 2,
                                         .connectivity = -1,
                                         .position = {.interior = 2},
                                         .largest_capture = 4,
                                         .multi_capture_moves = -2});
    for (const Side side : {Side::first, Side::second}) {
        const int sign = side == Side::first ? 1 : -1;
        const auto parts = evaluator.breakdown(board, side);
        EXPECT_EQ(parts.material, 2 * sign);
        EXPECT_EQ(parts.permanent, 0);
        EXPECT_EQ(parts.vulnerability, 3 * sign);
        EXPECT_EQ(parts.capture_opportunities, 8 * sign);
        EXPECT_EQ(parts.connectivity, -sign);
        EXPECT_EQ(parts.position, 2 * sign);
        EXPECT_EQ(parts.largest_capture, 4 * sign);
        EXPECT_EQ(parts.multi_capture_moves, -2 * sign);
        EXPECT_EQ(parts.total(), 16 * sign);
        EXPECT_EQ(evaluator.evaluate(board, side), 16 * sign);
    }
    const WeightedEvaluator<> vulnerability_only({.material = 0, .vulnerability = 3});
    EXPECT_EQ(vulnerability_only.evaluate(board, Side::first), 3);
    EXPECT_EQ(vulnerability_only.evaluate(board, Side::second), -3);
}

TEST(WeightedEvaluatorTest, BoundsTheCombinedScoreAndUsesExactTerminalMargin) {
    // Only hole 3 is vacant. Corner 0 is permanent (its neighbours are 1,4,5).
    const auto occupied = CompetitionGeometry::valid_cell_mask ^ (Bitboard{1} << 3);
    const auto board = Board<>::from_stones(1, occupied ^ 1).value();
    constexpr auto max_weight = std::numeric_limits<std::int32_t>::max();
    const WeightedEvaluator<> evaluator({.material = 0, .permanent = max_weight});
    // The vacant corner has three neighbours. Of the 33 permanent stones, one is first's.
    EXPECT_EQ(evaluator.breakdown(board, Side::first).permanent, -31LL * max_weight);
    EXPECT_EQ(evaluator.evaluate(board, Side::first), -board_size);
    EXPECT_EQ(evaluator.evaluate(board, Side::second), board_size);

    const auto full = Board<>::from_stones(1, CompetitionGeometry::valid_cell_mask ^ 1).value();
    for (const Side side : {Side::first, Side::second}) {
        EXPECT_EQ(evaluator.evaluate(full, side), full.score(side));
        EXPECT_EQ(evaluator.breakdown(full, side).total(), full.score(side));
    }
}

TEST(WeightedEvaluatorTest, DrivesAlphaBetaMoveSelection) {
    const WeightedEvaluator<Small> centre_only({.material = 0, .position = {.interior = 1}});
    AlphaBetaPlayer<Small, WeightedEvaluator<Small>> strategy({.max_depth = 1}, centre_only);
    EXPECT_EQ(strategy.choose_move(Board<Small>{}, Side::first, {}).move, Move{3});
}
} // namespace
} // namespace pretahovana
