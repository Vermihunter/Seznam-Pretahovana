#include <core/alpha_beta_player.hpp>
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
} // namespace
} // namespace pretahovana
