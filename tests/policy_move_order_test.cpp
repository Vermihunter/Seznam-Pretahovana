#include <neural/inference/policy_value_predictor.hpp>
#include <players/classical/alpha_beta_player.hpp>
#include <search/alphabeta/depth_limited_negamax.hpp>

#include <gtest/gtest.h>

#include <thread>

namespace pretahovana {
namespace {
using Geo = HexGeometry<1>;
using TestBoard = Board<Geo>;
using Priors = decltype(PolicyValuePrediction<Geo>::priors);

class FixedPolicy final : public PolicyValuePredictor<Geo> {
public:
    FixedPolicy() : PolicyValuePredictor("order-test") {}
    Priors priors{};
    bool fail = false;
    mutable unsigned calls = 0;

private:
    Prediction predict_nonterminal(const Position&) const override {
        ++calls;
        if (fail)
            throw std::runtime_error("inference failed");
        return {.priors = priors};
    }
};

struct Trace final : IEvaluator<Geo> {
    explicit Trace(Bitboard legal) : legal(legal) {}
    Bitboard legal;
    mutable std::vector<int> holes;
    int estimate_for_first(const TestBoard& child) const override {
        holes.push_back(std::countr_zero(child.occupancy() & legal));
        return 0;
    }
};

TEST(PolicyMoveOrderTest, TriesCachedThenPvThenLegalPriorsIncludingZero) {
    const auto board = TestBoard::from_stones(1, 2).value();
    Trace trace(board.legal_moves());
    FixedPolicy policy;
    policy.priors = {std::numeric_limits<double>::quiet_NaN(), 1, 0, 0.1, 0, 0.45, 0.45};
    TranspositionTable table(1024);
    table.store({PositionKey::from(board, Side::first), 0, ScoreBound::exact, 0, Move{3}});
    const std::array hint{Move{4}};
    auto search = detail::alpha_beta_iteration(board, Side::first, 1, trace, {}, -8, 8, hint,
                                               &table, &policy);
    ASSERT_TRUE(std::holds_alternative<AlphaBetaResult>(search));
    EXPECT_EQ(trace.holes, (std::vector<int>{3, 4, 5, 6, 2}));
    EXPECT_EQ(std::get<AlphaBetaResult>(search).move, Move{2});
    EXPECT_EQ(policy.calls, 1u);
}

TEST(PolicyMoveOrderTest, HintCutoffAndForcedMoveNeedNoPolicyInference) {
    FixedPolicy policy;
    const auto board = TestBoard::from_stones(1, 2).value();
    Trace trace(board.legal_moves());
    const std::array hint{Move{4}};
    detail::alpha_beta_iteration(board, Side::first, 1, trace, {}, -1, 0, hint, nullptr, &policy);
    EXPECT_EQ(trace.holes, (std::vector<int>{4}));
    const auto last = TestBoard::from_stones(Geo::valid_cell_mask ^ 1, 0).value();
    detail::alpha_beta_iteration(last, Side::first, 1, trace, {}, -8, 8, {}, nullptr, &policy);
    EXPECT_EQ(policy.calls, 0u);
}

TEST(PolicyMoveOrderTest, PolicyFinishingAtTheDeadlineStopsBeforeSearchingItsChildren) {
    struct PausedPolicy final : PolicyValuePredictor<Geo> {
        PausedPolicy() : PolicyValuePredictor("slow-policy") {}
        using Clock = std::chrono::steady_clock;
        const Clock::time_point deadline = Clock::now() + std::chrono::milliseconds(100);
        Prediction predict_nonterminal(const Position& position) const override {
            if (position.board.occupancy())
                std::this_thread::sleep_until(deadline);
            Prediction prediction;
            prediction.priors[std::countr_zero(position.board.legal_moves())] = 1;
            return prediction;
        }
    } policy;
    const auto result =
        alpha_beta_negamax(TestBoard{}, Side::first, 2, MaterialEvaluator<Geo>{},
                           SearchLimits{.deadline = policy.deadline}, -8, 8, {}, &policy);
    ASSERT_TRUE(std::holds_alternative<AbortedSearch>(result));
    EXPECT_EQ(std::get<AbortedSearch>(result).nodes_visited, 2u);
}

TEST(PolicyMoveOrderTest, FallsBackToClassicalOrderingOnInvalidOrUnavailablePriors) {
    const auto board = TestBoard::from_stones(1, 2).value();
    const auto trace_order = [&](FixedPolicy* policy) {
        Trace trace(board.legal_moves());
        detail::alpha_beta_iteration(board, Side::second, 1, trace, {}, -8, 8, {}, nullptr, policy);
        return trace.holes;
    };
    const auto classical = trace_order(nullptr);
    FixedPolicy policy;
    for (double invalid : {-0.1, 1.1, std::numeric_limits<double>::quiet_NaN(), 0.2}) {
        policy.priors[5] = invalid;
        EXPECT_EQ(trace_order(&policy), classical);
    }
    policy.fail = true;
    EXPECT_EQ(trace_order(&policy), classical);
}

TEST(PolicyMoveOrderTest, PreservesFixedDepthResultsAndExactEndgames) {
    const auto board = TestBoard::from_stones(1, 2).value();
    struct ReversePolicy final : PolicyValuePredictor<Geo> {
        ReversePolicy() : PolicyValuePredictor("reverse") {}
        Prediction predict_nonterminal(const Position& position) const override {
            Prediction prediction;
            const auto legal = position.board.legal_moves();
            prediction.priors[std::bit_width(legal) - 1] = 1;
            return prediction;
        }
    };
    auto policy = std::make_shared<ReversePolicy>();
    for (auto side : {Side::first, Side::second}) {
        for (int depth = 1; depth <= std::popcount(board.legal_moves()); ++depth) {
            MaterialEvaluator<Geo> material;
            const auto oracle = depth_limited_negamax(board, side, depth, material);
            const auto guided =
                iterative_deepening(board, side, material, {}, depth, 65536, policy.get());
            EXPECT_EQ(guided.completed_depth, depth);
            EXPECT_EQ(guided.score, oracle.score);
            EXPECT_EQ(guided.move, oracle.move);
        }
    }
}
} // namespace
} // namespace pretahovana
