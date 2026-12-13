#include <evaluation/neural/neural_leaf_evaluator.hpp>
#include <players/classical/alpha_beta_player.hpp>

#include <gtest/gtest.h>

#include <thread>

namespace pretahovana {
namespace {
using Geometry = HexGeometry<1>;
using BoardType = Board<Geometry>;
using Clock = std::chrono::steady_clock;
using Leaf = NeuralLeafEvaluator<Geometry>;
using Player = AlphaBetaPlayer<Geometry, Leaf>;

class Predictor final : public PolicyValuePredictor<Geometry> {
public:
    using Value = std::function<double(const Position&)>;
    Predictor(Value value, std::string id)
        : PolicyValuePredictor(std::move(id)), value_(std::move(value)) {}

private:
    Prediction predict_nonterminal(const Position& position) const override {
        return {.value = value_(position)};
    }
    Value value_;
};

Leaf leaf(Predictor::Value value, std::string id = "test") {
    return Leaf(std::make_unique<Predictor>(std::move(value), std::move(id)));
}

TEST(NeuralLeafEvaluatorTest, ConvertsTheActualMoversPredictionToNearestStone) {
    auto evaluator = leaf([](const auto& p) { return p.to_move == Side::first ? 0.5 : -0.25; });
    EXPECT_EQ(evaluator.evaluate_leaf({}, Side::first, Clock::time_point::max()), 4);
    EXPECT_EQ(evaluator.evaluate_leaf({}, Side::second, Clock::time_point::max()), -2);
}

TEST(NeuralLeafEvaluatorTest, RejectsInvalidValuesWithoutPublishingASearchScore) {
    auto evaluator = leaf([](const auto&) { return std::numeric_limits<double>::quiet_NaN(); });
    EXPECT_FALSE(evaluator.evaluate_leaf({}, Side::first, Clock::time_point::max()));
    EXPECT_THROW(alpha_beta_negamax(BoardType{}, Side::first, 1, evaluator), std::runtime_error);
}

TEST(NeuralLeafEvaluatorTest, FullBoardUsesExactMarginAndEndgameAgreesWithExhaustiveSearch) {
    unsigned calls = 0;
    auto evaluator = leaf([&](const auto&) {
        ++calls;
        return 0.9;
    });
    const auto full = BoardType::from_stones(0b0001111, 0b1110000).value();
    EXPECT_EQ(evaluator.evaluate_leaf(full, Side::second, Clock::time_point::max()), -1);
    EXPECT_EQ(calls, 0u);
    Player player({.max_depth = 1, .endgame_empties = 3}, std::move(evaluator));
    const auto board = BoardType::from_stones(3, 24).value();
    for (Side side : {Side::first, Side::second}) {
        const auto expected = exhaustive_negamax(board, side);
        const auto result = player.choose_move(board, side, {});
        EXPECT_EQ(result.completed_depth, 3);
        EXPECT_EQ(result.exact_score, expected.score);
        EXPECT_EQ(result.move, expected.move);
    }
}

TEST(NeuralLeafEvaluatorTest, CheckpointsSearchTheSameRootWithIndependentTables) {
    for (const int hole : {6, 2}) {
        // At depth two the original mover owns the target hole if it was picked first.
        auto evaluator = leaf(
            [=](const auto& p) {
                return (p.board.first_stones() & (Bitboard{1} << hole)) ? 1.0 : 0.0;
            },
            "checkpoint-" + std::to_string(hole));
        Player player({.max_depth = 2, .table_bytes = 65536}, std::move(evaluator));
        const auto result = player.choose_move({}, Side::first, {});
        EXPECT_EQ(result.completed_depth, 2);
        EXPECT_EQ(result.move, Move{static_cast<std::uint8_t>(hole)});
    }
}

TEST(NeuralLeafEvaluatorTest,
     UnavailablePredictionRetainsPreviousDepthAndExpiredSearchSkipsInference) {
    unsigned calls = 0;
    auto evaluator = leaf([&](const auto& p) {
        ++calls;
        if (p.to_move == Side::first)
            throw std::runtime_error("inference failed at depth two");
        return (p.board.first_stones() & (Bitboard{1} << 5)) ? -1.0 : 0.0;
    });
    Player player({.max_depth = 2}, std::move(evaluator));
    auto result = player.choose_move({}, Side::first, {.deadline = Clock::time_point::min()});
    EXPECT_EQ(result.move, Move{0});
    EXPECT_EQ(calls, 0u);
    result = player.choose_move({}, Side::first, {});
    EXPECT_EQ(result.move, Move{5});
    EXPECT_EQ(result.completed_depth, 1);
    EXPECT_FALSE(result.exact_score);
    EXPECT_EQ(calls, 8u);
}

TEST(NeuralLeafEvaluatorTest, ALeafFinishingAfterTheDeadlineCannotReplaceTheCompletedIteration) {
    const auto deadline = Clock::now() + std::chrono::milliseconds(100);
    auto evaluator = leaf([&](const auto& p) {
        if (p.to_move == Side::first)
            std::this_thread::sleep_until(deadline);
        return (p.board.first_stones() & (Bitboard{1} << 4)) ? -1.0 : 0.0;
    });
    Player player({.max_depth = 2}, std::move(evaluator));
    const auto result = player.choose_move({}, Side::first, {.deadline = deadline});
    EXPECT_EQ(result.completed_depth, 1);
    EXPECT_EQ(result.move, Move{4});
    EXPECT_FALSE(result.exact_score);
}
} // namespace
} // namespace pretahovana
