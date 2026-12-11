#include "../app/remote_player_options.hpp"
#include <core/board_text.hpp>
#include <gtest/gtest.h>

namespace pretahovana::cli {

TEST(RemotePlayerOptionsTest, VulnerabilityAndMaterialChooseDifferentDepthOneMoves) {
    // At depth one, material breaks the tie at hole 0. Vulnerability favors hole 11.
    const auto board = decode_board(".o.oxxxx.ox.x...x.oo...xx.......ox...", Side::first).value();
    http::ClientConfig client{};
    std::string player;
    AlphaBetaOptions search{.max_depth = 1};

    const auto choose = [&](std::string_view name) {
        EXPECT_TRUE(parse_remote_option("--player", name, client, player, search));
        return player_factory(player, search)()->choose_move(board, Side::first, {});
    };
    EXPECT_EQ(choose("alpha-beta").move, Move{0});
    const auto weighted = choose("alpha-beta-vulnerability");
    EXPECT_EQ(weighted.move, Move{11});
    EXPECT_EQ(weighted.completed_depth, 1);
}

} // namespace pretahovana::cli
