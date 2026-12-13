#include <players/neural/neural_value_player.hpp>

#include <gtest/gtest.h>

#include <thread>

namespace pretahovana {
namespace {
using Geometry = HexGeometry<1>;
using TestBoard = Board<Geometry>;
using Clock = std::chrono::steady_clock;

class ValuePredictor final : public PolicyValuePredictor<Geometry> {
public:
    explicit ValuePredictor(std::function<double(const Position&)> evaluate)
        : PolicyValuePredictor("value-test"), evaluate_(std::move(evaluate)) {}

private:
    Prediction predict_nonterminal(const Position& position) const override {
        return {.value = evaluate_(position)};
    }
    std::function<double(const Position&)> evaluate_;
};

TEST(NeuralValuePlayerTest, LooksOneMoveAheadFromEitherSeatAndNegatesTheOpponentsValue) {
    const auto board = TestBoard::from_stones(1, 2).value();
    for (Side side : {Side::first, Side::second}) {
        int hole = 2;
        NeuralValuePlayer<Geometry> player(
            std::make_unique<ValuePredictor>([&](const auto& position) {
                TestBoard expected = board;
                const auto next =
                    expected.play_unchecked(side, Move{static_cast<std::uint8_t>(hole)});
                EXPECT_EQ(position.to_move, next);
                EXPECT_EQ(position.board.first_stones(), expected.first_stones());
                EXPECT_EQ(position.board.second_stones(), expected.second_stones());
                return hole++ == 4 ? -0.75 : 0.5;
            }));
        const auto result = player.choose_move(board, side, {});
        EXPECT_EQ(result.move, Move{4});
        EXPECT_EQ(result.nodes_visited, 5u);
        EXPECT_EQ(result.completed_depth, 1);
    }
}

TEST(NeuralValuePlayerTest, ScoresFinalPlacementIncludingCapturesWithoutInference) {
    const auto board = TestBoard::from_stones(0b1111100, 0b0000010).value();
    NeuralValuePlayer<Geometry> player(std::make_unique<ValuePredictor>([](const auto&) {
        ADD_FAILURE() << "Terminal position reached the network";
        return 0.0;
    }));
    for (Side side : {Side::first, Side::second}) {
        auto after = board;
        after.play_unchecked(side, Move{0});
        const auto result = player.choose_move(board, side, {});
        EXPECT_EQ(result.move, Move{0});
        EXPECT_EQ(result.exact_score, after.score(side));
        EXPECT_EQ(result.nodes_visited, 1u);
    }
}

TEST(NeuralValuePlayerTest, KeepsFirstTiedMoveAndRestrictsSuccessorsToBudget) {
    unsigned calls = 0;
    NeuralValuePlayer<Geometry> player(
        std::make_unique<ValuePredictor>([&](const auto&) { return ++calls == 1 ? 0.75 : -0.5; }));
    const auto board = TestBoard::from_stones(1, 2).value();
    const auto result = player.choose_move(board, Side::second, {.node_limit = 3});
    EXPECT_EQ(result.move, Move{3});
    EXPECT_EQ(calls, 3u);
    EXPECT_EQ(result.completed_depth, 0);
}

TEST(NeuralValuePlayerTest, RetainsBestCompletedSuccessorWhenNextEvaluationRunsLate) {
    const auto deadline = Clock::now() + std::chrono::milliseconds(100);
    unsigned calls = 0;
    NeuralValuePlayer<Geometry> player(std::make_unique<ValuePredictor>([&](const auto&) {
        ++calls;
        if (calls == 3)
            std::this_thread::sleep_until(deadline);
        return -0.25 * calls;
    }));
    const auto board = TestBoard::from_stones(1, 2).value();
    const auto result = player.choose_move(board, Side::first, {.deadline = deadline});
    EXPECT_EQ(result.move, Move{3});
    EXPECT_EQ(result.nodes_visited, 2u);
    EXPECT_EQ(result.completed_depth, 0);
    EXPECT_EQ(calls, 3u);
}

TEST(NeuralValuePlayerTest, SkipsFullBoardsAndReturnsLegalFallbackWithoutBudgetOrOnFailure) {
    unsigned calls = 0;
    NeuralValuePlayer<Geometry> player(std::make_unique<ValuePredictor>([&](const auto&) -> double {
        ++calls;
        throw std::runtime_error("inference failed");
    }));
    EXPECT_FALSE(player
                     .choose_move(TestBoard::from_stones(Geometry::valid_cell_mask, 0).value(),
                                  Side::first, {})
                     .move);
    const auto board = TestBoard::from_stones(1, 2).value();
    EXPECT_EQ(player.choose_move(board, Side::second, {.node_limit = 0}).move, Move{2});
    EXPECT_EQ(player.choose_move(board, Side::second, {.deadline = Clock::time_point::min()}).move,
              Move{2});
    EXPECT_EQ(calls, 0u);
    EXPECT_EQ(player.choose_move(board, Side::second, {}).move, Move{2});
    EXPECT_EQ(calls, 1u);
}
} // namespace
} // namespace pretahovana
