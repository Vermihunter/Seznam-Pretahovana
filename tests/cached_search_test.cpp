#include <players/classical/alpha_beta_player.hpp>
#include <search/alphabeta/depth_limited_negamax.hpp>
#include <search/alphabeta/symmetry_transposition_table.hpp>

#include <gtest/gtest.h>

namespace pretahovana {
namespace {
using Geometry = HexGeometry<1>;
using SmallBoard = Board<Geometry>;
const MaterialEvaluator<Geometry> material;

TEST(CachedSearchTest, TriesTheTableMoveBeforePvAndCapturesWithoutRepeatingMoves) {
    const auto board = SmallBoard::from_stones(0b0001010, 0b0010000).value();
    struct Trace final : IEvaluator<Geometry> {
        Bitboard legal;
        mutable std::vector<int> holes;
        explicit Trace(Bitboard legal) : legal(legal) {}
        int estimate_for_first(const SmallBoard& child) const override {
            holes.push_back(std::countr_zero(child.occupancy() & legal));
            return child.score(Side::first);
        }
    };
    const auto order = [&](Move cached, Move pv) {
        Trace trace(board.legal_moves());
        TranspositionTable table(1024);
        table.store({PositionKey::from(board, Side::first), 0, ScoreBound::exact, -7, cached});
        const std::array hint{pv};
        detail::alpha_beta_iteration(board, Side::first, 1, trace, {}, -7, 7, hint, &table);
        return trace.holes;
    };
    // Hole 6 captures a stone. All other legal placements are quiet.
    EXPECT_EQ(order(Move{5}, Move{2}), (std::vector<int>{5, 2, 6, 0}));
    EXPECT_EQ(order(Move{6}, Move{6}), (std::vector<int>{6, 0, 2, 5}));
}

TEST(CachedSearchTest, InvalidTableMoveCannotSetTheOrderOrCauseACutoff) {
    const auto board = SmallBoard::from_stones(0b0001010, 0b0010000).value();
    const auto expected = alpha_beta_negamax(board, Side::first, 1, material, -7, 5);
    for (auto move : {Move{1}, Move{7}, Move{255}}) {
        TranspositionTable table(1024);
        table.store({PositionKey::from(board, Side::first), 1, ScoreBound::lower, 7, move});
        const auto result = std::get<AlphaBetaResult>(
            detail::alpha_beta_iteration(board, Side::first, 1, material, {}, -7, 5, {}, &table));
        EXPECT_EQ(result.score, expected.score);
        EXPECT_EQ(result.move, expected.move);
        EXPECT_EQ(result.nodes_visited, expected.nodes_visited);
    }
}

TEST(CachedSearchTest, PlayerReusesTranspositionsWithinAMove) {
    AlphaBetaPlayer<Geometry> player({.max_depth = 6});
    const SmallBoard board;
    const auto uncached = iterative_deepening(board, Side::first, material, {}, 6);
    const auto cached = player.choose_move(board, Side::first, {});
    EXPECT_EQ(cached.completed_depth, 6);
    EXPECT_EQ(cached.move, uncached.move);
    EXPECT_LT(cached.nodes_visited, uncached.nodes_visited);
}

TEST(CachedSearchTest, ReplaysAWarmExactLineInEveryOrientation) {
    const auto board = SmallBoard::from_stones(0b0001010, 0b0010000).value();
    const int depth = std::popcount(board.legal_moves());
    SymmetryTranspositionTable<Geometry> table(64 * 1024);
    const auto search = [&](const SmallBoard& position, SearchLimits limits) {
        return detail::alpha_beta_iteration<Geometry, decltype(table)>(
            position, Side::first, depth, material, limits, -8, 8, {}, &table);
    };
    const auto expected = depth_limited_negamax(board, Side::first, depth, material).score;
    ASSERT_EQ(std::get<AlphaBetaResult>(search(board, {})).score, expected);

    for (const auto& orientation : HexSymmetry<Geometry>::all()) {
        auto position = SmallBoard::from_stones(orientation.transform(board.first_stones()),
                                                orientation.transform(board.second_stones()))
                            .value();
        const auto result = search(position, {.node_limit = 1});
        ASSERT_TRUE(std::holds_alternative<AlphaBetaResult>(result));
        const auto& hit = std::get<AlphaBetaResult>(result);
        ASSERT_EQ(hit.principal_variation.size(), depth);
        EXPECT_EQ(hit.move, hit.principal_variation.front());
        EXPECT_EQ(hit.score, expected);

        auto turn = Side::first;
        int remaining = depth;
        int score = expected;
        for (auto move : hit.principal_variation) {
            const auto next = position.play(turn, move);
            ASSERT_TRUE(next);
            turn = *next;
            score = -score;
            EXPECT_EQ(depth_limited_negamax(position, turn, --remaining, material).score, score);
        }
    }
}

TEST(CachedSearchTest, MatchesUnprunedSearchAtEveryHorizonAndReturnsACompleteLine) {
    // A one-slot table also exercises PV links displaced by collisions.
    for (auto bytes : {TranspositionTable::bytes_per_slot, std::size_t{64 * 1024}}) {
        for (auto board : {SmallBoard{}, SmallBoard::from_stones(1, 2).value()}) {
            for (auto side : {Side::first, Side::second}) {
                const int empty = std::popcount(board.legal_moves());
                for (int depth = 1; depth <= empty; ++depth) {
                    const auto oracle = depth_limited_negamax(board, side, depth, material);
                    const auto cached =
                        iterative_deepening(board, side, material, {}, depth, bytes);
                    EXPECT_EQ(cached.score, oracle.score);
                    EXPECT_EQ(cached.move, oracle.move);
                    ASSERT_EQ(cached.principal_variation.size(), depth);
                    auto replay = board;
                    auto turn = side;
                    int remaining = depth;
                    int score = oracle.score;
                    for (auto move : cached.principal_variation) {
                        auto next = replay.play(turn, move);
                        ASSERT_TRUE(next);
                        turn = *next;
                        score = -score;
                        EXPECT_EQ(depth_limited_negamax(replay, turn, --remaining, material).score,
                                  score);
                    }
                }
            }
        }
    }
}

TEST(CachedSearchTest, ReusesOnlyScoresThatProveTheRequestedWindowAtThisDepth) {
    const SmallBoard board;
    const auto key = PositionKey::from(board, Side::first);
    TranspositionTable table(64 * 1024);
    const auto search = [&](int depth, int alpha, int beta) {
        return std::get<AlphaBetaResult>(detail::alpha_beta_iteration(
            board, Side::first, depth, material, {}, alpha, beta, {}, &table));
    };
    for (const auto bound : {ScoreBound::upper, ScoreBound::lower, ScoreBound::exact}) {
        table.clear();
        const int alpha = bound == ScoreBound::upper ? 1 : -8;
        const int beta = bound == ScoreBound::lower ? 1 : 8;
        const auto first = search(1, alpha, beta);
        const auto entry = table.lookup(key);
        ASSERT_TRUE(entry);
        EXPECT_EQ(entry->bound, bound);
        const auto second = search(1, alpha, beta);
        EXPECT_EQ(second.nodes_visited, 1u);
        EXPECT_EQ(second.score, first.score);
        EXPECT_EQ(second.bound, bound);
        if (bound != ScoreBound::exact) {
            const auto wide = search(1, -8, 8);
            EXPECT_GT(wide.nodes_visited, 1u);
            EXPECT_EQ(wide.bound, ScoreBound::exact);
        }
        const auto deeper = search(2, -8, 8);
        EXPECT_GT(deeper.nodes_visited, 1u);
        EXPECT_EQ(deeper.score, depth_limited_negamax(board, Side::first, 2, material).score);
        EXPECT_EQ(search(1, -8, 8).score, first.score);
    }
}

TEST(CachedSearchTest, InterruptedIterationKeepsThePreviousExactEntry) {
    const SmallBoard board;
    TranspositionTable table(64 * 1024);
    const auto run = [&](int depth, SearchLimits limits) {
        return detail::alpha_beta_iteration(board, Side::first, depth, material, limits, -8, 8, {},
                                            &table);
    };
    const auto completed = std::get<AlphaBetaResult>(run(1, {}));
    for (const auto limits : {SearchLimits{.node_limit = 5},
                              SearchLimits{.deadline = std::chrono::steady_clock::now()}}) {
        EXPECT_TRUE(std::holds_alternative<AbortedSearch>(run(3, limits)));
        const auto entry = table.lookup(PositionKey::from(board, Side::first));
        ASSERT_TRUE(entry);
        EXPECT_EQ(entry->depth, 1);
        EXPECT_EQ(entry->bound, ScoreBound::exact);
        EXPECT_EQ(entry->score, completed.score);
    }
}

TEST(CachedSearchTest, SeparateSearchesUseTheirOwnEvaluatorConfiguration) {
    struct PreferHole final : IEvaluator<Geometry> {
        explicit PreferHole(int hole) : target(Bitboard{1} << hole) {}
        Bitboard target;
        int estimate_for_first(const SmallBoard& board) const override {
            return (board.first_stones() & target) ? 1 : 0;
        }
    };
    for (int target : {0, 6}) {
        const PreferHole evaluator(target);
        auto result = iterative_deepening(SmallBoard{}, Side::first, evaluator, {}, 3, 64 * 1024);
        const auto expected = depth_limited_negamax(SmallBoard{}, Side::first, 3, evaluator);
        EXPECT_EQ(result.move, expected.move);
        EXPECT_EQ(result.score, expected.score);
    }
}

} // namespace
} // namespace pretahovana
