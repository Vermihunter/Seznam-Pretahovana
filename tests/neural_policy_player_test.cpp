#include <players/neural/neural_policy_player.hpp>

#include <gtest/gtest.h>

#include <thread>

namespace pretahovana {
namespace {
using Geometry = HexGeometry<1>;
using TestBoard = Board<Geometry>;
using Clock = std::chrono::steady_clock;

class FakePredictor final : public PolicyValuePredictor<Geometry> {
public:
    FakePredictor() : PolicyValuePredictor("fake") {}
    std::function<Prediction(const Position&)> evaluate;
    mutable unsigned calls = 0;

private:
    Prediction predict_nonterminal(const Position& position) const override {
        ++calls;
        return evaluate(position);
    }
};

class NeuralPolicyPlayerTest : public testing::Test {
protected:
    // The player owns the predictor. The fixture configures and observes the fake.
    FakePredictor& fake;
    NeuralPolicyPlayer<Geometry> player;
    const TestBoard board = TestBoard::from_stones(1, 2).value();

    explicit NeuralPolicyPlayerTest(
        std::unique_ptr<FakePredictor> predictor = std::make_unique<FakePredictor>())
        : fake(*predictor), player(std::move(predictor)) {}
};

TEST_F(NeuralPolicyPlayerTest, EvaluatesCurrentPositionOnceAndBreaksLegalTiesByHole) {
    fake.evaluate = [&](const auto& position) {
        EXPECT_EQ(position.board.first_stones(), board.first_stones());
        EXPECT_EQ(position.board.second_stones(), board.second_stones());
        EXPECT_EQ(position.to_move, Side::second);
        FakePredictor::Prediction prediction;
        prediction.priors = {0.6, 0, 0, 0.2, 0, 0.2, 0};
        return prediction;
    };
    const auto result = player.choose_move(board, Side::second, {.node_limit = 1});
    EXPECT_EQ(result.move, Move{3});
    EXPECT_EQ(result.nodes_visited, 1u);
    EXPECT_EQ(fake.calls, 1u);
}

TEST_F(NeuralPolicyPlayerTest, SkipsInferenceForFullBoardsAndExhaustedBudgets) {
    const auto full = TestBoard::from_stones(Geometry::valid_cell_mask, 0).value();
    EXPECT_FALSE(player.choose_move(full, Side::first, {}).move);
    EXPECT_EQ(player.choose_move(board, Side::first, {.node_limit = 0}).move, Move{2});
    const auto expired =
        player.choose_move(board, Side::first, {.deadline = Clock::time_point::min()});
    EXPECT_EQ(expired.move, Move{2});
    EXPECT_EQ(expired.nodes_visited, 0u);
    EXPECT_EQ(fake.calls, 0u);
}

TEST_F(NeuralPolicyPlayerTest, ReturnsFirstLegalMoveOnInferenceError) {
    fake.evaluate = [](const auto&) -> FakePredictor::Prediction {
        throw std::runtime_error("inference failed");
    };
    EXPECT_EQ(player.choose_move(board, Side::first, {}).move, Move{2});
    EXPECT_EQ(fake.calls, 1u);
}

TEST_F(NeuralPolicyPlayerTest, DiscardsPredictionThatFinishesAfterDeadline) {
    const auto deadline = Clock::now() + std::chrono::milliseconds(100);
    fake.evaluate = [&](const auto&) {
        std::this_thread::sleep_until(deadline);
        FakePredictor::Prediction prediction;
        prediction.priors[5] = 1;
        return prediction;
    };
    EXPECT_EQ(player.choose_move(board, Side::first, {.deadline = deadline}).move, Move{2});
    EXPECT_EQ(fake.calls, 1u);
}
} // namespace
} // namespace pretahovana
