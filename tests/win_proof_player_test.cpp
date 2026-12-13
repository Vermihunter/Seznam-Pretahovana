#include <cli/remote/remote_player_options.hpp>
#include <core/board/board_text.hpp>

#include <gtest/gtest.h>

#include <numeric>
#include <random>

namespace pretahovana::cli {
namespace {

auto proof_player() {
    http::ClientConfig client{};
    RemotePlayerOptions settings;
    // A one-ply fallback makes the independent endgame proof easy to distinguish.
    settings.search.max_depth = 1;
    EXPECT_TRUE(parse_remote_option("--player", "alpha-beta-proof", client, settings));
    return player_factory(settings)();
}

TEST(WinProofPlayerTest, FindsTheOnlyWinningMoveForEitherColour) {
    auto player = proof_player();
    for (Side side : {Side::first, Side::second}) {
        const auto board = decode_board(".oo.x.oo.xx.....xxo....xxx.o..xx..ooo", side).value();
        const auto result = player->choose_move(board, side, {});
        EXPECT_EQ(result.move, Move{14});
        EXPECT_EQ(result.forced_win, true);
        EXPECT_FALSE(result.exact_score.has_value());
    }
}

TEST(WinProofPlayerTest, MatchesExactEndgamesAndKeepsTheFallbackOnLosses) {
    auto player = proof_player();
    AlphaBetaPlayer<CompetitionGeometry, WeightedEvaluator<>> fallback(
        {.max_depth = 1}, WeightedEvaluator<>({.material = 1, .vulnerability = 1}));
    std::mt19937 rng(173);
    for (int sample = 0; sample < 48; ++sample) {
        Board<> board;
        Side side = Side::first;
        std::array<int, board_size> order;
        std::iota(order.begin(), order.end(), 0);
        std::shuffle(order.begin(), order.end(), rng);
        const int remaining = 3 + sample % 5;
        for (int i = 0; i < board_size - remaining; ++i)
            side = board.play_unchecked(side, Move{static_cast<std::uint8_t>(order[i])});
        const auto best = alpha_beta_negamax(board, side, remaining, MaterialEvaluator<>{});
        const auto result = player->choose_move(board, side, {});
        ASSERT_TRUE(result.move);
        ASSERT_EQ(result.forced_win, best.score > 0);
        if (best.score < 0) {
            EXPECT_EQ(result.move, fallback.choose_move(board, side, {}).move);
        } else {
            const auto next = board.play(side, *result.move);
            ASSERT_TRUE(next);
            EXPECT_LT(alpha_beta_negamax(board, *next, remaining - 1, MaterialEvaluator<>{}).score,
                      0);
        }
    }
}

TEST(WinProofPlayerTest, KeepsALegalFallbackWithinAnExhaustedBudget) {
    auto player = proof_player();
    const auto board = decode_board(".oo.x.oo.xx.....xxo....xxx.o..xx..ooo", Side::second).value();
    for (auto limit : {SearchLimits{std::chrono::steady_clock::now()},
                       SearchLimits{std::chrono::steady_clock::time_point::max(), 1}}) {
        const auto result = player->choose_move(board, Side::second, limit);
        ASSERT_TRUE(result.move);
        EXPECT_TRUE(board.legal_moves() & (Bitboard{1} << result.move->hole));
        EXPECT_LE(result.nodes_visited, limit.node_limit);
    }
}

} // namespace
} // namespace pretahovana::cli
