#include <evaluation/material_evaluator.hpp>

#include <gtest/gtest.h>

namespace pretahovana {
namespace {

template <class Geometry>
class MaterialEvaluatorTest : public testing::Test {};
using Geometries =
    testing::Types<HexGeometry<1>, HexGeometry<2>, CompetitionGeometry, HexGeometry<4>>;
TYPED_TEST_SUITE(MaterialEvaluatorTest, Geometries);

TYPED_TEST(MaterialEvaluatorTest, EmptyBoardIsEven) {
    const MaterialEvaluator<TypeParam> evaluator;
    const Board<TypeParam> empty;
    EXPECT_EQ(evaluator.evaluate(empty, Side::first), 0);
    EXPECT_EQ(evaluator.evaluate(empty, Side::second), 0);
}

TYPED_TEST(MaterialEvaluatorTest, CountsEachSidesStonesOnAnUnfinishedBoard) {
    const auto board = Board<TypeParam>::from_stones(0b000001, 0b110100).value();
    const MaterialEvaluator<TypeParam> evaluator;
    EXPECT_EQ(evaluator.evaluate(board, Side::first), -2);
    EXPECT_EQ(evaluator.evaluate(board, Side::second), 2);
}

TYPED_TEST(MaterialEvaluatorTest, PrefersTheLargerOfTwoWinningMargins) {
    constexpr auto mask = TypeParam::valid_cell_mask;
    const auto sweep = Board<TypeParam>::from_stones(mask, 0).value();
    const auto one_opposing_stone = Board<TypeParam>::from_stones(mask ^ 1, 1).value();
    const MaterialEvaluator<TypeParam> evaluator;
    EXPECT_EQ(evaluator.evaluate(sweep, Side::first), TypeParam::board_size);
    EXPECT_EQ(evaluator.evaluate(one_opposing_stone, Side::first), TypeParam::board_size - 2);
}

} // namespace
} // namespace pretahovana
