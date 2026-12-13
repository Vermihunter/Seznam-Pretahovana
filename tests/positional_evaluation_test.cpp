#include <evaluation/features/positional_evaluation.hpp>

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdlib>
#include <limits>

namespace pretahovana {
namespace {

template <int Radius>
void check_position_weights() {
    using Geometry = HexGeometry<Radius>;
    constexpr PositionalWeights weights{.corner = 7, .edge = -2, .interior = 3};
    for (int hole = 0; hole < Geometry::board_size; ++hole) {
        SCOPED_TRACE(testing::Message() << "radius=" << Radius << " hole=" << hole);
        const auto [q, r] = Geometry::to_axial(hole).value();
        const int s = -q - r;
        const int distance = std::max({std::abs(q), std::abs(r), std::abs(s)});
        int expected = weights.interior;
        if (distance == Radius) {
            expected = (q == 0 || r == 0 || s == 0) ? weights.corner : weights.edge;
        }

        const auto board = Board<Geometry>::from_stones(Bitboard{1} << hole, 0).value();
        EXPECT_EQ(positional_advantage(board, Side::first, weights), expected);
        EXPECT_EQ(positional_advantage(board, Side::second, weights), -expected);
    }
}

TEST(PositionalEvaluationTest, EquivalentHolesHaveTheSameWeightAcrossAllBoardSizes) {
    check_position_weights<1>();
    check_position_weights<2>();
    check_position_weights<3>();
    check_position_weights<4>();
}

TEST(PositionalEvaluationTest, WeightsApplyToBothSidesAndCanBeChanged) {
    // First has corner 0 and edge 1. Second has centre 18.
    const auto board = Board<>::from_stones(3, Bitboard{1} << 18).value();
    EXPECT_EQ(positional_advantage(board, Side::first, {}), 0);
    constexpr PositionalWeights weights{.corner = 7, .edge = -2, .interior = 3};
    EXPECT_EQ(positional_advantage(board, Side::first, weights), 2);
    EXPECT_EQ(positional_advantage(board, Side::second, weights), -2);
    EXPECT_EQ(positional_advantage(board, Side::first, {.edge = 4, .interior = -1}), 5);
}

TEST(PositionalEvaluationTest, MultipleStonesCanExceedOneWeightsRange) {
    // Both ends of the top row are corners.
    const auto board = Board<>::from_stones(0, 0b1001).value();
    constexpr auto weight = std::numeric_limits<std::int32_t>::max();
    EXPECT_EQ(positional_advantage(board, Side::second, {.corner = weight}), 2LL * weight);
}

} // namespace
} // namespace pretahovana
