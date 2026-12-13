#include <evaluation/material_evaluator.hpp>
#include <search/alphabeta/depth_limited_negamax.hpp>
#include <search/alphabeta/iterative_deepening.hpp>

#include <gtest/gtest.h>

#include <vector>

namespace pretahovana {
namespace {
using Geometry = HexGeometry<1>;
using SmallBoard = Board<Geometry>;
const MaterialEvaluator<Geometry> material;

struct RecordingEvaluator final : IEvaluator<Geometry> {
    mutable std::vector<SmallBoard> positions;
    int estimate_for_first(const SmallBoard& board) const override {
        positions.push_back(board);
        return board.score(Side::first);
    }
};

TEST(IterativeDeepeningTest, SearchesPreviousBestMoveFirstAtTheNextDepth) {
    RecordingEvaluator evaluator;
    const auto board = SmallBoard::from_stones(0b0001010, 0b0010000).value();
    iterative_deepening(board, Side::first, evaluator, {}, 2);
    // Four depth-one leaves precede the first position reached at depth two.
    ASSERT_GT(evaluator.positions.size(), 4u);
    EXPECT_NE(evaluator.positions[4].first_stones() & (Bitboard{1} << 6), 0u);
}

TEST(IterativeDeepeningTest, UsesTheHintOnlyAlongItsLegalPrefix) {
    const SmallBoard board;
    const auto first_leaf = [&](const std::vector<Move>& hint) {
        RecordingEvaluator evaluator;
        const auto iteration =
            alpha_beta_negamax(board, Side::first, 2, evaluator, {}, -8, 8, hint);
        EXPECT_TRUE(std::holds_alternative<AlphaBetaResult>(iteration));
        return evaluator.positions.at(0);
    };
    const auto valid = first_leaf({Move{5}, Move{4}});
    EXPECT_EQ(valid.first_stones(), 1u << 5);
    EXPECT_EQ(valid.second_stones(), 1u << 4);
    EXPECT_EQ(first_leaf({Move{5}, Move{5}}).second_stones(), 1u);
    EXPECT_EQ(first_leaf({Move{255}, Move{4}}).second_stones(), 1u << 1);

    RecordingEvaluator evaluator;
    const std::array hint{Move{5}, Move{4}};
    alpha_beta_negamax(board, Side::first, 2, evaluator, {}, -8, 8, hint);
    const auto sibling =
        std::find_if(evaluator.positions.begin(), evaluator.positions.end(),
                     [](const auto& position) { return position.first_stones() == 1u; });
    ASSERT_NE(sibling, evaluator.positions.end());
    EXPECT_EQ(sibling->second_stones(), 1u << 1);
}

TEST(IterativeDeepeningTest, FallsBackBeforeAnyIterationCompletes) {
    const auto board = SmallBoard::from_stones(1, 2).value();
    for (const SearchLimits limits : {SearchLimits{.node_limit = 0}, SearchLimits{.node_limit = 2},
                                      SearchLimits{.deadline = std::chrono::steady_clock::now()}}) {
        const auto result = iterative_deepening(board, Side::first, material, limits);
        EXPECT_EQ(result.move, Move{2});
        EXPECT_FALSE(result.score);
        EXPECT_TRUE(result.principal_variation.empty());
        EXPECT_EQ(result.completed_depth, 0);
        EXPECT_LE(result.nodes_visited, limits.node_limit);
    }
}

TEST(IterativeDeepeningTest, InterruptedSecondIterationRetainsTheCompletedCapture) {
    // At depth one, playing 6 captures 4. The fallback would have been hole 0.
    const auto board = SmallBoard::from_stones(0b0001010, 0b0010000).value();
    const auto first = alpha_beta_negamax(board, Side::first, 1, material);
    ASSERT_EQ(first.move, Move{6});
    const auto budget = first.nodes_visited + 3;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::minutes(1);
    const auto result = iterative_deepening(board, Side::first, material,
                                            {.deadline = deadline, .node_limit = budget});
    EXPECT_EQ(result.completed_depth, 1);
    EXPECT_EQ(result.score, first.score);
    EXPECT_EQ(result.move, first.move);
    EXPECT_EQ(result.principal_variation, first.principal_variation);
    EXPECT_EQ(result.nodes_visited, budget);
}

TEST(IterativeDeepeningTest, StopsAtTerminalDepthWithExactResultAndCumulativeStatistics) {
    const auto board = SmallBoard::from_stones(3, 24).value();
    const auto exact = exhaustive_negamax(board, Side::second);
    std::uint64_t nodes = 0, cutoffs = 0;
    std::vector<Move> hint;
    for (int depth = 1; depth <= 3; ++depth) {
        const auto iteration = std::get<AlphaBetaResult>(
            alpha_beta_negamax(board, Side::second, depth, material, {}, -8, 8, hint));
        hint = iteration.principal_variation;
        nodes += iteration.nodes_visited;
        cutoffs += iteration.cutoffs;
    }
    const auto result = iterative_deepening(board, Side::second, material, {});
    EXPECT_EQ(result.move, exact.move);
    EXPECT_EQ(result.score, exact.score);
    EXPECT_EQ(result.completed_depth, 3);
    EXPECT_EQ(result.nodes_visited, nodes);
    EXPECT_EQ(result.cutoffs, cutoffs);
    EXPECT_EQ(result.principal_variation, hint);
}

TEST(IterativeDeepeningTest, CompletedLineContainsOptimalRepliesAtEveryPly) {
    const auto start = SmallBoard::from_stones(1, 2).value();
    for (Side first : {Side::first, Side::second}) {
        for (int depth = 1; depth <= 5; ++depth) {
            const auto result = iterative_deepening(start, first, material, {}, depth);
            ASSERT_EQ(result.principal_variation.size(), depth);
            EXPECT_EQ(result.move, result.principal_variation.front());
            auto board = start;
            auto side = first;
            int remaining = depth;
            for (Move move : result.principal_variation) {
                const int score = depth_limited_negamax(board, side, remaining, material).score;
                const auto opponent = board.play(side, move);
                ASSERT_TRUE(opponent);
                side = *opponent;
                EXPECT_EQ(-depth_limited_negamax(board, side, --remaining, material).score, score);
            }
        }
    }
}

TEST(IterativeDeepeningTest, TerminalBoardHasAScoreAndNoMove) {
    const auto board = SmallBoard::from_stones(Geometry::valid_cell_mask, 0).value();
    const auto result = iterative_deepening(board, Side::second, material, {.node_limit = 0});
    EXPECT_FALSE(result.move);
    EXPECT_TRUE(result.principal_variation.empty());
    EXPECT_EQ(result.score, -Geometry::board_size);
    EXPECT_EQ(result.nodes_visited, 0u);
    EXPECT_EQ(result.completed_depth, 0);
}

} // namespace
} // namespace pretahovana
