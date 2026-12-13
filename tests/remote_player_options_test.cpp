#include <cli/remote/remote_player_options.hpp>
#include <core/board/board_text.hpp>

#include <gtest/gtest.h>

namespace pretahovana::cli {

TEST(RemotePlayerOptionsTest, VulnerabilityAndMaterialChooseDifferentDepthOneMoves) {
    // At depth one, material breaks the tie at hole 0. Vulnerability favors hole 11.
    const auto board = decode_board(".o.oxxxx.ox.x...x.oo...xx.......ox...", Side::first).value();
    http::ClientConfig client{};
    RemotePlayerOptions player;
    player.search.max_depth = 1;

    const auto choose = [&](std::string_view name) {
        EXPECT_TRUE(parse_remote_option("--player", name, client, player));
        return player_factory(player)()->choose_move(board, Side::first, {});
    };
    EXPECT_EQ(choose("alpha-beta").move, Move{0});
    const auto weighted = choose("alpha-beta-vulnerability");
    EXPECT_EQ(weighted.move, Move{11});
    EXPECT_EQ(weighted.completed_depth, 1);
    EXPECT_EQ(choose("alpha-beta-vulnerability-reuse").move, Move{11});
}

TEST(RemotePlayerOptionsTest, ReuseVariantKeepsItsOwnCacheUntilReset) {
    const auto board = decode_board("x.o...o.o...ooo..x.oxx....xx..o.....o", Side::second).value();
    http::ClientConfig client{};
    RemotePlayerOptions options;
    options.search.max_depth = 4;
    ASSERT_TRUE(parse_remote_option("--player", "alpha-beta-vulnerability-reuse", client, options));
    const auto player = player_factory(options)();
    const auto cold = player->choose_move(board, Side::second, {});
    const auto warm = player->choose_move(board, Side::second, {});
    EXPECT_EQ(cold.move, warm.move);
    EXPECT_LT(warm.nodes_visited, cold.nodes_visited);
    player->reset();
    EXPECT_EQ(player->choose_move(board, Side::second, {}).nodes_visited, cold.nodes_visited);
}

} // namespace pretahovana::cli
