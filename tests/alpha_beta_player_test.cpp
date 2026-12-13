#include <players/classical/random_player.hpp>
#include <players/classical/alpha_beta_player.hpp>
#include <core/game/opening.hpp>
#include <gtest/gtest.h>

namespace pretahovana {
namespace {
using Geometry = HexGeometry<1>;
using SmallBoard = Board<Geometry>;

TEST(AlphaBetaPlayerTest, ReportsCompletedSearchThroughThePlayerInterface) {
    const auto board = SmallBoard::from_stones(3, 24).value();
    AlphaBetaPlayer<Geometry> player({.max_depth = 3});
    IPlayer<Geometry>& strategy = player;
    const auto result = strategy.choose_move(board, Side::first, {});
    EXPECT_EQ(result.move, Move{6});
    EXPECT_EQ(result.completed_depth, 3);
    EXPECT_GT(result.nodes_visited, 0u);
    EXPECT_GT(result.cutoffs, 0u);
}

class PreferLastHole final : public IEvaluator<Geometry> {
    int estimate_for_first(const SmallBoard& board) const override {
        return (board.first_stones() & (Bitboard{1} << 6)) ? 1 : 0;
    }
};

TEST(AlphaBetaPlayerTest, UsesConfiguredEvaluatorAndDepth) {
    AlphaBetaPlayer<Geometry, PreferLastHole> player({.max_depth = 1}, PreferLastHole{});
    const auto result = player.choose_move(SmallBoard{}, Side::first, {});
    EXPECT_EQ(result.move, Move{6});
    EXPECT_EQ(result.completed_depth, 1);
}

TEST(AlphaBetaPlayerTest, UsesTheTighterNodeLimitAndResetsBetweenTurns) {
    AlphaBetaPlayer<Geometry> player({.node_limit = 10});
    EXPECT_EQ(player.choose_move(SmallBoard{}, Side::first, {.node_limit = 3}).nodes_visited, 3u);
    EXPECT_EQ(player.choose_move(SmallBoard{}, Side::first, {}).nodes_visited, 10u);

    const auto expired = player.choose_move(SmallBoard{}, Side::first, {std::chrono::steady_clock::now()});
    EXPECT_EQ(expired.move, Move{0});
    EXPECT_EQ(expired.completed_depth, 0);
    EXPECT_EQ(expired.nodes_visited, 0u);
}

TEST(AlphaBetaPlayerTest, SolvesSeededEndgamesAtTheThreshold) {
    constexpr int threshold = 5;
    AlphaBetaPlayer<> player({.max_depth = 1, .endgame_empties = threshold});
    for (unsigned seed = 0; seed < 10; ++seed) {
        SCOPED_TRACE(seed);
        auto board = generate_opening(seed).board;
        Side side = Side::first;
        RandomPlayer<> random(seed);
        while (std::popcount(board.legal_moves()) > threshold + 1) {
            const auto move = random.choose_move(board, side, {}).move.value();
            side = board.play_unchecked(side, move);
        }
        const auto shallow = player.choose_move(board, side, {});
        EXPECT_EQ(shallow.completed_depth, 1);
        EXPECT_FALSE(shallow.exact_score);

        for (int empty = threshold; empty >= threshold - 1; --empty) {
            const auto move = random.choose_move(board, side, {}).move.value();
            side = board.play_unchecked(side, move);
            const auto oracle = exhaustive_negamax(board, side);
            const auto solved = player.choose_move(board, side, {});
            EXPECT_EQ(solved.completed_depth, empty);
            EXPECT_EQ(solved.move, oracle.move);
            EXPECT_EQ(solved.exact_score, oracle.score);
        }
    }
}

TEST(AlphaBetaPlayerTest, InterruptedEndgameRetainsLastCompletedMove) {
    const auto board = SmallBoard::from_stones(3, 24).value();
    AlphaBetaPlayer<Geometry> shallow({.max_depth = 1});
    const auto first = shallow.choose_move(board, Side::first, {});
    EXPECT_EQ(first.completed_depth, 1);
    EXPECT_FALSE(first.exact_score);

    AlphaBetaPlayer<Geometry> solver({.max_depth = 1, .endgame_empties = 3});
    const auto budget = first.nodes_visited + 1;
    const auto interrupted = solver.choose_move(board, Side::first, {.node_limit = budget});
    EXPECT_EQ(interrupted.nodes_visited, budget);
    EXPECT_EQ(interrupted.completed_depth, 1);
    EXPECT_EQ(interrupted.move, first.move);
    EXPECT_FALSE(interrupted.exact_score);
}
} // namespace
} // namespace pretahovana
