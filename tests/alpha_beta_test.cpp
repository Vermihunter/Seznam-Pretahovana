#include <evaluation/material_evaluator.hpp>
#include <search/alphabeta/alpha_beta.hpp>
#include <search/alphabeta/depth_limited_negamax.hpp>

#include <gtest/gtest.h>

#include <thread>

namespace pretahovana {
namespace {
using Geometry = HexGeometry<1>;
using SmallBoard = Board<Geometry>;

TEST(AlphaBetaTest, FullWindowOrdersFractionalStoneEstimatesAndPreservesTerminalMargins) {
    struct Fractional final : ILeafEvaluator<Geometry> {
        std::optional<int> evaluate_leaf(const SmallBoard& board, Side, Deadline) const override {
            return -100 - std::countr_zero(board.first_stones());
        }
    } evaluator;
    const auto one = alpha_beta_negamax(SmallBoard{}, Side::first, 1, evaluator);
    EXPECT_EQ(one.bound, ScoreBound::exact);
    EXPECT_EQ(one.move, Move{6});
    EXPECT_EQ(one.score, 106);
    const auto board = SmallBoard::from_stones(0b0000111, 0b1110000).value();
    const auto end = alpha_beta_negamax(board, Side::first, 1, evaluator);
    EXPECT_EQ(end.score, exhaustive_negamax(board, Side::first).score);
}

TEST(AlphaBetaTest, KeepsTheHintOnAFirstSearchedTieButResolvesStandaloneTiesByHole) {
    const std::array hint{Move{5}};
    const MaterialEvaluator<Geometry> evaluator;
    for (auto ties : {RootTieBreak::first_searched, RootTieBreak::lowest_hole}) {
        const auto iteration = detail::alpha_beta_iteration<Geometry>(
            SmallBoard{}, Side::first, 1, evaluator, {}, -detail::full_search_bound,
            detail::full_search_bound, hint, nullptr, nullptr, ties);
        const auto& result = std::get<AlphaBetaResult>(iteration);
        EXPECT_EQ(result.score, 1);
        EXPECT_EQ(result.move, ties == RootTieBreak::first_searched ? Move{5} : Move{0});
    }
}

TEST(AlphaBetaTest, ReusesAQuietCutoffAtTheSamePlyInSiblingPositions) {
    struct Trace final : IEvaluator<Geometry> {
        mutable std::array<std::vector<int>, Geometry::board_size> replies;
        int estimate_for_first(const SmallBoard& board) const override {
            const int reply = std::countr_zero(board.second_stones());
            replies[std::countr_zero(board.first_stones())].push_back(reply);
            return reply == 5 ? -1 : 0;
        }
    } evaluator;
    for (int run = 0; run < 2; ++run) {
        evaluator.replies = {};
        alpha_beta_negamax(SmallBoard{}, Side::first, 2, evaluator);
        // After root move 1, reply 5 causes a cutoff. Try it first after move 2.
        ASSERT_FALSE(evaluator.replies[1].empty());
        EXPECT_EQ(evaluator.replies[1].back(), 5);
        EXPECT_EQ(evaluator.replies[2], (std::vector<int>{5}));
        // At root move 5 the remembered reply is occupied.
        EXPECT_EQ(evaluator.replies[5], (std::vector<int>{0, 1, 2, 3, 4, 6}));
        EXPECT_EQ(evaluator.replies[0], (std::vector<int>{1, 2, 3, 4, 5, 6}));
    }
}

TEST(AlphaBetaTest, FullWindowMatchesReferenceScoreAndFirstOptimalMove) {
    const auto endgame = SmallBoard::from_stones(3, 24).value();
    const auto full = SmallBoard::from_stones(3, Geometry::valid_cell_mask ^ 3).value();
    const MaterialEvaluator<Geometry> evaluator;
    for (const auto& board : {SmallBoard{}, endgame, full}) {
        for (Side side : {Side::first, Side::second}) {
            for (int depth = 0; depth <= Geometry::board_size; ++depth) {
                const auto reference = depth_limited_negamax(board, side, depth, evaluator);
                const auto result = alpha_beta_negamax(board, side, depth, evaluator);
                EXPECT_EQ(result.score, reference.score);
                EXPECT_EQ(result.move, reference.move);
                EXPECT_EQ(result.bound, ScoreBound::exact);
            }
        }
    }
}

TEST(AlphaBetaTest, TriesTheLargestSimultaneousCaptureFirstAtACutoff) {
    // Hole 10 flips one stone and reaches beta. Hole 18 flips both 11 and 12.
    const auto board = Board<>::from_stones(0xF2, 0x1801).value();
    const auto result = alpha_beta_negamax(board, Side::first, 1, MaterialEvaluator<>{}, 0, 5);
    EXPECT_EQ(result.move, Move{18});
    EXPECT_EQ(result.score, 7);
    EXPECT_EQ(result.nodes_visited, 2u);
    EXPECT_EQ(result.cutoffs, 1u);
}

TEST(AlphaBetaTest, FinalPlacementBypassesAnUnavailableHorizonEvaluator) {
    struct Unavailable final : ILeafEvaluator<Geometry> {
        std::optional<int> evaluate_leaf(const SmallBoard&, Side, Deadline) const override {
            ADD_FAILURE() << "A terminal horizon must use the final stone count";
            return std::nullopt;
        }
    } evaluator;
    const auto board = SmallBoard::from_stones(0b0001011, 0b0110100).value();
    const auto exact = exhaustive_negamax(board, Side::first);
    const auto result = alpha_beta_negamax(board, Side::first, 7, evaluator);
    EXPECT_EQ(result.score, exact.score);
    EXPECT_EQ(result.principal_variation, (std::vector<Move>{Move{6}}));
    EXPECT_EQ(result.nodes_visited, 2u);
}

TEST(AlphaBetaTest, NarrowWindowsBoundTheFullDepthScore) {
    const auto board = SmallBoard::from_stones(3, 24).value();
    const MaterialEvaluator<Geometry> evaluator;
    const int exact = exhaustive_negamax(board, Side::first).score;
    for (int alpha = -8; alpha <= 7; ++alpha) {
        const int beta = alpha + 1;
        const auto result = alpha_beta_negamax(board, Side::first, 3, evaluator, alpha, beta);
        if (exact <= alpha) {
            EXPECT_EQ(result.bound, ScoreBound::upper);
            EXPECT_GE(result.score, exact);
            EXPECT_LE(result.score, alpha);
        } else {
            EXPECT_EQ(result.bound, ScoreBound::lower);
            EXPECT_LE(result.score, exact);
            EXPECT_GE(result.score, beta);
        }
    }
}

TEST(AlphaBetaTest, PrunesNodesFromCompetitionOpeningSearch) {
    // Four occupied holes leave 33 choices at the root and 32 replies per move.
    const auto board = Board<>::from_stones(3, 24).value();
    const MaterialEvaluator<> evaluator;
    const auto reference = depth_limited_negamax(board, Side::first, 2, evaluator);
    const auto result = alpha_beta_negamax(board, Side::first, 2, evaluator);
    EXPECT_EQ(result.score, reference.score);
    EXPECT_EQ(result.move, reference.move);
    EXPECT_GE(result.nodes_visited, 1u + 33u);
    EXPECT_LT(result.nodes_visited, 1u + 33u + 33u * 32u);
}

TEST(AlphaBetaTest, StatisticsAreLocalToEachSearch) {
    const SmallBoard board;
    const MaterialEvaluator<Geometry> evaluator;
    // At depth one, the first move scores +1 and immediately reaches beta.
    const auto start = std::chrono::steady_clock::now();
    const auto narrow = alpha_beta_negamax(board, Side::first, 1, evaluator, 0, 1);
    const auto end = std::chrono::steady_clock::now();
    EXPECT_EQ(narrow.nodes_visited, 2u);
    EXPECT_EQ(narrow.cutoffs, 1u);
    EXPECT_EQ(narrow.completed_depth, 1);
    EXPECT_GE(narrow.elapsed, std::chrono::steady_clock::duration::zero());
    EXPECT_LE(narrow.elapsed, end - start);

    const auto full = alpha_beta_negamax(board, Side::first, 1, evaluator);
    EXPECT_EQ(full.nodes_visited, 1u + Geometry::board_size);
    EXPECT_EQ(full.cutoffs, 0u);
    const auto leaf = alpha_beta_negamax(board, Side::first, 0, evaluator);
    EXPECT_EQ(leaf.nodes_visited, 1u);
    EXPECT_EQ(leaf.cutoffs, 0u);
    EXPECT_EQ(leaf.completed_depth, 0);
}

TEST(AlphaBetaTest, FinishingTheLastMoveDoesNotCountAsACutoff) {
    const auto board = SmallBoard::from_stones(Geometry::valid_cell_mask ^ 1, 0).value();
    const MaterialEvaluator<Geometry> evaluator;
    const auto result = alpha_beta_negamax(board, Side::first, 5, evaluator, 0, 1);
    EXPECT_EQ(result.bound, ScoreBound::lower);
    EXPECT_EQ(result.nodes_visited, 2u);
    EXPECT_EQ(result.cutoffs, 0u);
    EXPECT_EQ(result.completed_depth, 1);
}

TEST(AlphaBetaTest, ExpiredDeadlineStopsBeforeTheRoot) {
    SearchLimits limits;
    limits.deadline = std::chrono::steady_clock::now();
    const auto result =
        alpha_beta_negamax(SmallBoard{}, Side::first, 3, MaterialEvaluator<Geometry>{}, limits);
    ASSERT_TRUE(std::holds_alternative<AbortedSearch>(result));
    EXPECT_EQ(std::get<AbortedSearch>(result).nodes_visited, 0u);
    EXPECT_EQ(std::get<AbortedSearch>(result).cutoffs, 0u);
}

TEST(AlphaBetaTest, PollsAfter64NodesOnlyWhenTheEvaluatorOptsIn) {
    using TestGeometry = HexGeometry<2>; // The first root move's subtree spans more than 64 nodes.
    struct PausedLeaf final : ILeafEvaluator<TestGeometry> {
        explicit PausedLeaf(bool periodic) : periodic(periodic) {}
        bool supports_periodic_deadline_checks() const override {
            return periodic;
        }
        std::optional<int> evaluate_leaf(const Board<TestGeometry>&, Side,
                                         Deadline deadline) const override {
            // Simulate preemption during the first leaf, so the next deadline poll stops the search.
            if (first_leaf) {
                first_leaf = false;
                std::this_thread::sleep_until(deadline);
            }
            return 0;
        }
        bool periodic;
        mutable bool first_leaf = true;
    };

    struct Case {
        bool periodic;
        int depth;
        unsigned expected_nodes;
    };
    for (const Case test : {Case{false, 4, 5}, // Check immediately after the first leaf.
                            {true, 4, 64},     // Poll within the first root move's subtree.
                            {true, 1, 2}}) {   // Always check before starting the next root move.
        const PausedLeaf evaluator(test.periodic);
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(100);
        const auto result = alpha_beta_negamax(Board<TestGeometry>{}, Side::first, test.depth,
                                               evaluator, SearchLimits{.deadline = deadline});
        ASSERT_TRUE(std::holds_alternative<AbortedSearch>(result));
        EXPECT_EQ(std::get<AbortedSearch>(result).nodes_visited, test.expected_nodes);
    }
}

TEST(AlphaBetaTest, NodeBudgetAbortsEvenAfterSomeRootMovesWereScored) {
    const SmallBoard board;
    const MaterialEvaluator<Geometry> evaluator;
    for (std::uint64_t budget : {0u, 1u, 3u}) {
        const auto result = alpha_beta_negamax(board, Side::first, 1, evaluator,
                                               SearchLimits{.node_limit = budget});
        ASSERT_TRUE(std::holds_alternative<AbortedSearch>(result));
        EXPECT_EQ(std::get<AbortedSearch>(result).nodes_visited, budget);
    }
}

TEST(AlphaBetaTest, ExactBudgetCompletesAndOneNodeLessAborts) {
    const SmallBoard board;
    const MaterialEvaluator<Geometry> evaluator;
    const auto reference = alpha_beta_negamax(board, Side::second, 3, evaluator);
    SearchLimits limits{.node_limit = reference.nodes_visited - 1};
    const auto partial = alpha_beta_negamax(board, Side::second, 3, evaluator, limits);
    ASSERT_TRUE(std::holds_alternative<AbortedSearch>(partial));
    EXPECT_EQ(std::get<AbortedSearch>(partial).nodes_visited, limits.node_limit);
    EXPECT_GT(std::get<AbortedSearch>(partial).cutoffs, 0u);

    ++limits.node_limit;
    const auto complete = alpha_beta_negamax(board, Side::second, 3, evaluator, limits);
    ASSERT_TRUE(std::holds_alternative<AlphaBetaResult>(complete));
    const auto& result = std::get<AlphaBetaResult>(complete);
    EXPECT_EQ(result.move, reference.move);
    EXPECT_EQ(result.score, reference.score);
    EXPECT_EQ(result.bound, ScoreBound::exact);
    EXPECT_EQ(result.nodes_visited, limits.node_limit);
}

TEST(AlphaBetaTest, RejectsInvalidDepthOrWindow) {
    const MaterialEvaluator<Geometry> evaluator;
    EXPECT_THROW(alpha_beta_negamax(SmallBoard{}, Side::first, -1, evaluator),
                 std::invalid_argument);
    EXPECT_THROW(alpha_beta_negamax(SmallBoard{}, Side::first, 1, evaluator, 3, 3),
                 std::invalid_argument);
}

} // namespace
} // namespace pretahovana
