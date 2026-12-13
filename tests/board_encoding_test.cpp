#include <neural/inference/board_encoding.hpp>

#include <gtest/gtest.h>

#include <array>

namespace pretahovana::neural {

TEST(Neural, BoardFeaturesFollowHoleOrderFromTheSideToMove) {
    const auto board = Board<>::from_stones(1, Bitboard{1} << 36).value();
    for (Side side : {Side::first, Side::second}) {
        const auto features = encode_board(MctsPosition{board, side});
        ASSERT_EQ(features.dim(), 1);
        ASSERT_EQ(features.size(0), 74);
        ASSERT_EQ(features.scalar_type(), at::kFloat);
        ASSERT_TRUE(features.device().is_cpu());

        const auto values = features.accessor<float, 1>();
        const int own_hole = side == Side::first ? 0 : 36;
        const int opponent_hole = side == Side::first ? 36 : 0;
        for (int hole = 0; hole < 37; ++hole) {
            EXPECT_EQ(values[hole], hole == own_hole);
            EXPECT_EQ(values[37 + hole], hole == opponent_hole);
        }
    }
}

TEST(Neural, BatchPreservesRowOrderAndSideToMove) {
    using Geometry = HexGeometry<1>;
    using Position = MctsPosition<Geometry>;
    const std::array positions{Position{Board<Geometry>::from_stones(1, 2).value(), Side::first},
                               Position{Board<Geometry>::from_stones(4, 8).value(), Side::second},
                               Position{Board<Geometry>{}, Side::first}};

    const auto features = encode_boards<Geometry>(positions);
    ASSERT_EQ(features.dim(), 2);
    ASSERT_EQ(features.size(0), 3);
    ASSERT_EQ(features.size(1), 14);
    const auto values = features.accessor<float, 2>();
    for (int i = 0; i < 14; ++i) {
        EXPECT_EQ(values[0][i], i == 0 || i == 8);
        EXPECT_EQ(values[1][i], i == 3 || i == 9);
        EXPECT_EQ(values[2][i], 0);
    }
}

TEST(Neural, EmptyBatchRetainsFeatureWidth) {
    const auto features = encode_boards<CompetitionGeometry>({});
    ASSERT_EQ(features.dim(), 2);
    EXPECT_EQ(features.size(0), 0);
    EXPECT_EQ(features.size(1), 74);
}

} // namespace pretahovana::neural
