#include <neural/inference/board_encoding.hpp>
#include <neural/inference/device.hpp>
#include <neural/inference/legal_move_mask.hpp>

#include <ATen/ops/tensor.h>
#include <ATen/ops/zeros_like.h>
#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <limits>

namespace pretahovana::neural {
namespace {

constexpr auto negative_infinity = -std::numeric_limits<float>::infinity();

TEST(Neural, LegalMaskExcludesBothPlayersStonesInHoleOrder) {
    const auto board = Board<>::from_stones(1, Bitboard{1} << 36).value();
    const auto mask = legal_move_mask(encode_board(MctsPosition{board, Side::second}));
    ASSERT_EQ(mask.dim(), 1);
    ASSERT_EQ(mask.size(0), 37);
    ASSERT_EQ(mask.scalar_type(), at::kBool);
    const auto legal = mask.accessor<bool, 1>();
    for (int hole = 0; hole < 37; ++hole) {
        EXPECT_EQ(legal[hole], hole != 0 && hole != 36);
    }
}

TEST(Neural, ExtremeLogitsNormalizeOverLegalMovesOnly) {
    const auto board = Board<HexGeometry<1>>::from_stones(1, 0).value();
    const auto mask = legal_move_mask(encode_board(MctsPosition{board, Side::first}));
    const auto logits =
        at::tensor({1e20f, 10000.f, 9999.f, -10000.f, -10000.f, -10000.f, -10000.f});
    const auto probabilities = masked_softmax(logits, mask);
    const auto log_probabilities = masked_log_softmax(logits, mask);
    EXPECT_EQ(probabilities[0].item<float>(), 0);
    EXPECT_EQ(log_probabilities[0].item<float>(), negative_infinity);
    EXPECT_NEAR(probabilities.sum().item<float>(), 1.0, 1e-6);
    EXPECT_NEAR(probabilities[1].item<float>(), 1.0 / (1.0 + std::exp(-1.0)), 1e-6);
    EXPECT_NEAR(log_probabilities[3].item<float>(), -20000.0 - std::log1p(std::exp(-1.0)), 0.002);
}

TEST(Neural, TerminalRowHasZeroMassAlongsidePlayableRow) {
    using Geometry = HexGeometry<1>;
    using Position = MctsPosition<Geometry>;
    const std::array positions{
        Position{Board<Geometry>::from_stones(0b0111111, 0).value(), Side::first},
        Position{Board<Geometry>::from_stones(0b0111111, 0b1000000).value(), Side::second}};
    const auto features = encode_boards<Geometry>(positions).to(select_device("auto"));
    const auto mask = legal_move_mask(features);
    const auto logits = at::zeros_like(mask, features.options());
    const auto probabilities = masked_softmax(logits, mask);
    const auto log_probabilities = masked_log_softmax(logits, mask);
    EXPECT_EQ(probabilities[0][6].item<float>(), 1);
    EXPECT_EQ(probabilities[0].sum().item<float>(), 1);
    EXPECT_EQ(log_probabilities[0][6].item<float>(), 0);
    EXPECT_TRUE(probabilities[1].eq(0).all().item<bool>());
    EXPECT_TRUE(log_probabilities[1].eq(negative_infinity).all().item<bool>());
}

} // namespace
} // namespace pretahovana::neural
