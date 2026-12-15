#include <players/classical/score_player.hpp>
#include <search/alphabeta/negamax.hpp>

#include <gtest/gtest.h>

#include <random>

namespace pretahovana {
namespace {
void check_score_and_witness(ScorePlayer& player, const Board<>& board, Side side) {
    const auto optimum = exhaustive_negamax(board, side);
    const auto result = player.choose_move(board, side, {});
    ASSERT_EQ(result.exact_score, optimum.score);
    ASSERT_TRUE(result.move);
    auto child = board;
    const auto next = child.play(side, *result.move);
    ASSERT_TRUE(next);
    EXPECT_EQ(-exhaustive_negamax(child, *next).score, optimum.score);
}

TEST(ScoreProof, BothOrdersOfEveryFinalPairAgreeWithTheRulesEngine) {
    ScorePlayer player({.max_depth = 1});
    std::mt19937_64 random(1421);
    for (int a = 0; a < CompetitionGeometry::board_size; ++a) {
        for (int b = 0; b < a; ++b) {
            const auto occupied =
                CompetitionGeometry::valid_cell_mask ^ ((Bitboard{1} << a) | (Bitboard{1} << b));
            const auto first = random() & occupied;
            const auto board = Board<>::from_stones(first, occupied ^ first).value();
            for (auto mover : {Side::first, Side::second})
                check_score_and_witness(player, board, mover);
        }
    }
}
TEST(ScoreProof, ReusesLocalBoundsAcrossChangesToDistantPermanentStones) {
    constexpr Bitboard empty = 0x3f;
    const auto occupied = CompetitionGeometry::valid_cell_mask ^ empty;
    const auto nearby_own = Bitboard{0x54a940} & occupied;
    const auto distant = Bitboard{0x1fff} << 24;
    for (std::size_t table_bytes : {0, 64, 1024 * 1024}) {
        ScorePlayer player({.max_depth = 1, .table_bytes = table_bytes});
        for (auto outside_own :
             {Bitboard{0}, distant, static_cast<Bitboard>(distant & 0xaaaaaaaaaaaaULL)}) {
            const Bitboard first = nearby_own | outside_own;
            const auto board = Board<>::from_stones(first, occupied ^ first).value();
            for (auto mover : {Side::first, Side::second})
                check_score_and_witness(player, board, mover);
        }
    }
}

TEST(ScoreProof, ReservesNodesForAnExactResultOnAShortSearch) {
    // First 25 placements of the frozen v1 game at seed 7000.
    Board<> board;
    Side side = Side::first;
    for (std::uint8_t hole : {2,  18, 36, 17, 1, 19, 35, 16, 27, 24, 32, 14, 23,
                              12, 7,  28, 3,  9, 31, 0,  22, 33, 21, 34, 11})
        side = board.play(side, Move{hole}).value();
    ScorePlayer player({.max_depth = 37});
    const auto result = player.choose_move(board, side, {.node_limit = 100000});
    EXPECT_EQ(result.exact_score, 1);
    EXPECT_LE(result.nodes_visited, 100000U);
}

} // namespace
} // namespace pretahovana
