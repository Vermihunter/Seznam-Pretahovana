#include <evaluation/phase_evaluator.hpp>
#include <players/classical/alpha_beta_player.hpp>

#include <gtest/gtest.h>

namespace pretahovana {
namespace {

template <class Geometry>
void check_boundaries(int first_midgame_empty, int first_endgame_empty) {
    const PhaseEvaluator<Geometry> evaluator({.material = 1}, {.material = 0}, {.material = -1});
    auto check = [&](int empty, int weight) {
        SCOPED_TRACE(testing::Message() << "size=" << Geometry::board_size << " empty=" << empty);
        const int occupied = Geometry::board_size - empty;
        const auto first = (Bitboard{1} << occupied) - 1;
        const auto board = Board<Geometry>::from_stones(first, 0).value();
        for (const Side side : {Side::first, Side::second}) {
            const int expected = weight * board.score(side);
            EXPECT_EQ(evaluator.evaluate(board, side), expected);
            EXPECT_EQ(evaluator.breakdown(board, side).material, expected);
        }
    };
    check(first_midgame_empty + 1, 1);
    check(first_midgame_empty, 0);
    check(first_endgame_empty + 1, 0);
    check(first_endgame_empty, -1);
    check(1, -1);
    check(0, 1); // The actual margin overrides the endgame weight.
}

TEST(PhaseEvaluatorTest, ChangesWeightsAtBoardRelativeThirds) {
    check_boundaries<HexGeometry<1>>(4, 2);
    check_boundaries<HexGeometry<2>>(12, 6);
    check_boundaries<CompetitionGeometry>(24, 12);
    check_boundaries<HexGeometry<4>>(40, 20);
}

TEST(PhaseEvaluatorTest, AlphaBetaUsesThePhaseOfThePositionBeingScored) {
    using Geometry = HexGeometry<1>;
    // Five holes remain at the root. Every child has four and uses the midgame weights.
    const auto board = Board<Geometry>::from_stones(1, 2).value();
    const PhaseEvaluator<Geometry> evaluator({}, {.material = 0, .position = {.interior = 3}}, {});
    AlphaBetaPlayer<Geometry, PhaseEvaluator<Geometry>> player({.max_depth = 1}, evaluator);
    EXPECT_EQ(player.choose_move(board, Side::first, {}).move, Move{3});
}
} // namespace
} // namespace pretahovana
