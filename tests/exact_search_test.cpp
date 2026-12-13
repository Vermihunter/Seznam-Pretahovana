#include <core/game/opening.hpp>
#include <players/classical/alpha_beta_player.hpp>
#include <players/classical/random_player.hpp>
#include <search/alphabeta/negamax.hpp>

#include <gtest/gtest.h>

namespace pretahovana {
namespace {
using Small = HexGeometry<1>;

// Reachable after holes 0, 3, 1. Second loses by three with either 5 or 6;
// the other legal moves lose by more.
const auto tied_board = Board<Small>::from_stones(0b0000011, 0b0001000).value();
constexpr Bitboard tied_moves = (Bitboard{1} << 5) | (Bitboard{1} << 6);

TEST(ExactSearchTest, MatchesEveryOptimalMoveOnSeededEndgamesWithCacheCollisions) {
    constexpr auto one_slot = TranspositionTable::bytes_per_slot;
    for (unsigned seed = 41; seed <= 52; ++seed) {
        SCOPED_TRACE(seed);
        auto board = generate_opening(seed).board;
        Side side = Side::first;
        RandomPlayer<> player(seed);
        const int empties = 4 + static_cast<int>(seed % 3);
        while (std::popcount(board.legal_moves()) > empties) {
            const Move move = player.choose_move(board, side, {}).move.value();
            side = board.play_unchecked(side, move);
        }

        const int oracle_score = exhaustive_negamax(board, side).score;
        for (auto bytes : {one_slot, std::size_t{64 * 1024}}) {
            SCOPED_TRACE(bytes);
            AlphaBetaPlayer<> solver(
                {.max_depth = 1, .table_bytes = bytes, .endgame_empties = empties});
            const auto root = solver.choose_move(board, side, {});
            ASSERT_EQ(root.exact_score, oracle_score);
            ASSERT_TRUE(root.move);
            ASSERT_LT(root.move->hole, board_size);
            Bitboard expected_moves = 0;
            Bitboard optimized_moves = 0;
            for (std::uint8_t hole = 0; hole < board_size; ++hole) {
                auto child = board;
                const auto opponent = child.play(side, Move{hole});
                if (!opponent)
                    continue;
                const int oracle_reply = exhaustive_negamax(child, *opponent).score;
                const auto reply = solver.choose_move(child, *opponent, {});
                ASSERT_EQ(reply.exact_score, oracle_reply) << "hole " << int(hole);
                if (-oracle_reply == oracle_score)
                    expected_moves |= Bitboard{1} << hole;
                if (-*reply.exact_score == *root.exact_score)
                    optimized_moves |= Bitboard{1} << hole;
            }
            EXPECT_EQ(optimized_moves, expected_moves);
            EXPECT_NE(expected_moves & (Bitboard{1} << root.move->hole), 0u);
        }
    }
}

TEST(ExactSearchTest, CachedBoundsStillAllowEitherOptimalReplyWhenTheWindowWidens) {
    const MaterialEvaluator<Small> material;
    constexpr int depth = 4;
    constexpr int exact_score = -3;
    ASSERT_EQ(exhaustive_negamax(tied_board, Side::second).score, exact_score);
    for (const auto bound : {ScoreBound::lower, ScoreBound::upper}) {
        TranspositionTable table(64 * 1024);
        const auto search = [&](int alpha, int beta) {
            return std::get<AlphaBetaResult>(detail::alpha_beta_iteration(
                tied_board, Side::second, depth, material, {}, alpha, beta, {}, &table));
        };
        // Choose a window strictly to one side of the known score.
        const int alpha = bound == ScoreBound::lower ? exact_score - 2 : exact_score + 1;
        const int beta = alpha + 1;
        const auto narrow = search(alpha, beta);
        ASSERT_EQ(narrow.bound, bound);
        if (bound == ScoreBound::lower) {
            EXPECT_GE(narrow.score, beta);
            EXPECT_LE(narrow.score, exact_score);
        } else {
            EXPECT_LE(narrow.score, alpha);
            EXPECT_GE(narrow.score, exact_score);
        }
        const auto wide = search(-Small::board_size - 1, Small::board_size + 1);
        ASSERT_EQ(wide.bound, ScoreBound::exact);
        EXPECT_EQ(wide.score, exact_score);
        ASSERT_TRUE(wide.move);
        ASSERT_LT(wide.move->hole, Small::board_size);
        EXPECT_NE(tied_moves & (Bitboard{1} << wide.move->hole), 0u);
    }
}

TEST(ExactSearchTest, OneNodeShortOfSolvingPreservesTheLastCompletedDepth) {
    AlphaBetaPlayer<Small> solver({.max_depth = 1, .endgame_empties = 4});
    const auto solved = solver.choose_move(tied_board, Side::second, {});
    ASSERT_EQ(solved.exact_score, -3);
    const auto interrupted =
        solver.choose_move(tied_board, Side::second, {.node_limit = solved.nodes_visited - 1});
    AlphaBetaPlayer<Small> depth_three({.max_depth = 3});
    const auto previous = depth_three.choose_move(tied_board, Side::second, {});
    EXPECT_EQ(interrupted.completed_depth, 3);
    EXPECT_EQ(interrupted.move, previous.move);
    EXPECT_FALSE(interrupted.exact_score);

    const auto retry = solver.choose_move(tied_board, Side::second, {});
    EXPECT_EQ(retry.exact_score, -3);
    ASSERT_TRUE(retry.move);
    ASSERT_LT(retry.move->hole, Small::board_size);
    EXPECT_NE(tied_moves & (Bitboard{1} << retry.move->hole), 0u);
}
} // namespace
} // namespace pretahovana
