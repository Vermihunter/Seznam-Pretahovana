#include <core/mcts_player.hpp>
#include <gtest/gtest.h>

namespace pretahovana {

TEST(MctsPlayerTest, SharesTheConfiguredSeedButKeepsSearchWorkLocalToEachMove) {
    const MctsOptions options{.uct_exploration = 1, .simulation_limit = 10, .seed = 19};
    const Board<HexGeometry<1>> board;
    MctsPlayer<HexGeometry<1>> player(options, 2);
    std::mt19937 rng(options.seed);
    const auto expected = random_move(board.legal_moves(), rng);

    // One expansion fits beside the root. Replaying the same position reproduces that move.
    for (int i = 0; i < 2; ++i) {
        const auto result = player.choose_move(board, Side::first, {});
        EXPECT_EQ(result.move, expected);
        EXPECT_EQ(result.nodes_visited, 2u);
    }

    // A caller can impose a tighter budget on this turn.
    const auto fallback = player.choose_move(board, Side::first, {.node_limit = 0});
    EXPECT_EQ(fallback.move, Move{0});
    EXPECT_EQ(fallback.nodes_visited, 0u);
}

} // namespace pretahovana
