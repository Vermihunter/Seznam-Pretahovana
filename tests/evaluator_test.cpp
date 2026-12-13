#include <evaluation/evaluator.hpp>
#include <evaluation/material_evaluator.hpp>
#include <evaluation/phase_evaluator.hpp>
#include <evaluation/weighted_evaluator.hpp>

#include <gtest/gtest.h>

namespace pretahovana {
namespace {

// A simple positional preference makes it clear when the heuristic is used.
template <class Geometry>
class HoleZeroEvaluator final : public IEvaluator<Geometry> {
    int estimate_for_first(const Board<Geometry>& board) const override {
        EXPECT_FALSE(board.is_terminal());
        if (board.first_stones() & 1)
            return 2;
        if (board.second_stones() & 1)
            return -2;
        return 0;
    }
};

TEST(EvaluatorDeadlineTest, OnlyBuiltInClassicalEvaluatorsOptInByDefault) {
    using Geometry = HexGeometry<1>;
    const auto periodic = [](const ILeafEvaluator<Geometry>& evaluator) {
        return evaluator.supports_periodic_deadline_checks();
    };
    EXPECT_FALSE(periodic(HoleZeroEvaluator<Geometry>{}));
    EXPECT_TRUE(periodic(MaterialEvaluator<Geometry>{}));
    EXPECT_TRUE(periodic(WeightedEvaluator<Geometry>{}));
    EXPECT_TRUE(periodic(PhaseEvaluator<Geometry>{}));
}

template <class Geometry>
class EvaluatorTest : public testing::Test {};
using Geometries =
    testing::Types<HexGeometry<1>, HexGeometry<2>, CompetitionGeometry, HexGeometry<4>>;
TYPED_TEST_SUITE(EvaluatorTest, Geometries);

TYPED_TEST(EvaluatorTest, ReversesTheEstimateForTheOppositePerspective) {
    const HoleZeroEvaluator<TypeParam> evaluator;
    for (Side side : {Side::first, Side::second}) {
        const auto board = Board<TypeParam>::from_stones(1, 2).value();
        EXPECT_EQ(evaluator.evaluate(board, side), side == Side::first ? 2 : -2);
        EXPECT_EQ(evaluator.evaluate(Board<TypeParam>{}, side), 0);
    }
}

TYPED_TEST(EvaluatorTest, ReturnsExactTerminalMarginForBothSides) {
    const HoleZeroEvaluator<TypeParam> evaluator;
    const auto full = Board<TypeParam>::from_stones(1, TypeParam::valid_cell_mask ^ 1).value();
    EXPECT_EQ(evaluator.evaluate(full, Side::first), 2 - TypeParam::board_size);
    EXPECT_EQ(evaluator.evaluate(full, Side::second), TypeParam::board_size - 2);
}

} // namespace
} // namespace pretahovana
