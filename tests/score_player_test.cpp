#include <cli/remote/remote_player_options.hpp>
#include <core/board/board_text.hpp>
#include <core/game/opening.hpp>

#include <gtest/gtest.h>

#include <numeric>
#include <random>

namespace pretahovana::cli {
namespace {
auto score_player(int depth) {
    http::ClientConfig client;
    RemotePlayerOptions settings;
    settings.search.max_depth = depth;
    if (!parse_remote_option("--player", "alpha-beta-score", client, settings))
        throw std::logic_error("score player is not registered");
    return player_factory(settings)();
}

TEST(ScorePlayer, MaximizesFinalStoneMarginForEitherSeat) {
    auto player = score_player(1);
    std::mt19937 rng(7619);
    std::array<int, board_size> order;
    std::iota(order.begin(), order.end(), 0);
    for (int sample = 0; sample < 48; ++sample) {
        Board<> board;
        Side side = Side::first;
        std::shuffle(order.begin(), order.end(), rng);
        const int remaining = 3 + sample % 6;
        for (int i = 0; i < board_size - remaining; ++i)
            side = board.play_unchecked(side, Move{static_cast<std::uint8_t>(order[i])});
        for (Side mover : {Side::first, Side::second}) {
            const auto optimum = alpha_beta_negamax(board, mover, remaining, MaterialEvaluator<>{});
            const auto result = player->choose_move(board, mover, {});
            ASSERT_TRUE(result.move);
            auto child = board;
            const auto next = child.play(mover, *result.move).value();
            EXPECT_EQ(-alpha_beta_negamax(child, next, remaining - 1, MaterialEvaluator<>{}).score,
                      optimum.score);
            EXPECT_EQ(result.exact_score, optimum.score);
        }
        player->reset();
    }
}

TEST(ScorePlayer, MatchesChampionAtFixedOpeningDepth) {
    auto player = score_player(3);
    AlphaBetaOptions options;
    options.max_depth = 3;
    WinProofPlayer champion(options);
    for (unsigned seed = 0; seed < 8; ++seed) {
        const auto board = generate_opening(seed).board;
        for (auto mover : {Side::first, Side::second}) {
            EXPECT_EQ(player->choose_move(board, mover, {}).move,
                      champion.choose_move(board, mover, {}).move);
        }
    }
}

TEST(ScorePlayer, ReturnsLegalMoveOnInterruption) {
    const auto board = decode_board(".oo.x.oo.xx.....xxo....xxx.o..xx..ooo", Side::second).value();
    auto player = score_player(37);
    for (const std::uint64_t nodes : {0, 1, 200}) {
        const auto result = player->choose_move(
            board, Side::second, {std::chrono::steady_clock::time_point::max(), nodes});
        ASSERT_TRUE(result.move);
        EXPECT_TRUE(board.legal_moves() & (Bitboard{1} << result.move->hole));
        EXPECT_LE(result.nodes_visited, nodes);
    }
    const auto expired =
        player->choose_move(board, Side::second, {std::chrono::steady_clock::now()});
    ASSERT_TRUE(expired.move);
    EXPECT_TRUE(board.legal_moves() & (Bitboard{1} << expired.move->hole));
}
} // namespace
} // namespace pretahovana::cli
