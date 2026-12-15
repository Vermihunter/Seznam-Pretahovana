#include <core/board/board.hpp>
#include <evaluation/features/capture_potential.hpp>
#include <evaluation/features/multi_capture_threats.hpp>
#include <evaluation/features/vulnerability.hpp>
#include <players/classical/random_player.hpp>
#include <search/alphabeta/classical_move_order.hpp>

#include <gtest/gtest.h>

#include <initializer_list>

namespace pretahovana {
namespace {

constexpr Bitboard stones(std::initializer_list<int> holes) {
    Bitboard mask = 0;
    for (int hole : holes) {
        mask |= Bitboard{1} << hole;
    }
    return mask;
}

TEST(CapturesTest, TwoFriendlyNeighboursAreInsufficientAtCorner) {
    const auto board = Board<>::from_stones(stones({4}), stones({0})).value();
    EXPECT_EQ(board.captures(Side::first, Move{1}), 0u);
}

TEST(CapturesTest, ThirdNeighbourIncludingPlacementCapturesCornerForSecond) {
    const auto board = Board<>::from_stones(stones({0}), stones({4, 5})).value();
    EXPECT_EQ(board.captures(Side::second, Move{1}), stones({0}));
}

TEST(CapturesTest, FlipsBothAdjacentEnemiesButLeavesSurroundedDistantEnemyAlone) {
    const auto first = stones({1, 4, 5, 6, 7});
    const auto second = stones({0, 11, 12});
    const auto board = Board<>::from_stones(first, second).value();
    EXPECT_EQ(board.captures(Side::first, Move{18}), stones({11, 12}));
    EXPECT_EQ(board.first_stones(), first);
    EXPECT_EQ(board.second_stones(), second);
}

TEST(CapturesTest, CapturedStoneCannotHelpCaptureAnotherCandidate) {
    const auto board = Board<>::from_stones(stones({5, 6}), stones({11, 12})).value();
    // Hole 12 would have three friendly neighbours only after hole 11 flips.
    EXPECT_EQ(board.captures(Side::first, Move{18}), stones({11}));
}

TEST(CapturesTest, IllegalPlacementReturnsNoCaptures) {
    const auto board = Board<>::from_stones(stones({1, 4, 5}), stones({0})).value();
    EXPECT_EQ(board.captures(Side::first, Move{1}), 0u);
    EXPECT_EQ(board.captures(Side::first, Move{255}), 0u);
}

TEST(CapturesTest, SeveralPlacementsThreatenTheSameStoneWithoutChaining) {
    const auto board = Board<>::from_stones(stones({5, 6}), stones({11, 12})).value();
    // Both 10 and 18 can flip 11. Flipping 11 cannot help flip 12 on that turn.
    EXPECT_EQ(board.captures(Side::first, Move{10}), stones({11}));
    EXPECT_EQ(board.captures(Side::first, Move{18}), stones({11}));
    EXPECT_EQ(vulnerable_stones(board, Side::second), stones({11}));
}

TEST(CapturesTest, CapturePlacementsAndVulnerableStonesMatchEverySmallBoardMove) {
    using Geometry = HexGeometry<1>;
    for (Bitboard first = 0; first <= Geometry::valid_cell_mask; ++first) {
        for (Bitboard second = 0; second <= Geometry::valid_cell_mask; ++second) {
            const auto board = Board<Geometry>::from_stones(first, second);
            if (!board)
                continue;
            for (Side side : {Side::first, Side::second}) {
                Bitboard placements = 0;
                Bitboard threatened = 0;
                for (std::uint8_t hole = 0; hole < Geometry::board_size; ++hole) {
                    const Bitboard flips = board->captures(side, Move{hole});
                    if (flips)
                        placements |= Bitboard{1} << hole;
                    threatened |= flips;
                }
                const Side defender = side == Side::first ? Side::second : Side::first;
                ASSERT_EQ(board->capturing_moves(side), placements);
                ASSERT_EQ(vulnerable_stones(*board, defender), threatened);
            }
        }
    }
}

TEST(CapturePotentialTest, CountsEachPlacementAndTargetPair) {
    const auto board = Board<>::from_stones(stones({5, 6, 7}), stones({11, 12})).value();
    // Hole 11 can flip from 10, 17 or 18. Hole 12 can flip from 13, 18 or 19.
    const auto first = capture_potential(board, Side::first);
    EXPECT_EQ(first.total_opportunities, 6);
    EXPECT_EQ(first.distinct_stones, 2);

    // Second can flip hole 6 from either 1 or 2.
    const auto second = capture_potential(board, Side::second);
    EXPECT_EQ(second.total_opportunities, 2);
    EXPECT_EQ(second.distinct_stones, 1);
}

TEST(CapturePotentialTest, MatchesEveryLegalPlacementInSeededGames) {
    for (unsigned seed = 0; seed < 20; ++seed) {
        SCOPED_TRACE(seed);
        Board<> board;
        Side turn = Side::first;
        RandomPlayer<> player(seed);
        for (;;) {
            for (Side attacker : {Side::first, Side::second}) {
                const auto eligible = detail::capture_targets(board, attacker);
                int opportunities = 0;
                Bitboard targets = 0;
                for (std::uint8_t hole = 0; hole < board_size; ++hole) {
                    const Bitboard flips = board.captures(attacker, Move{hole});
                    if (board.legal_moves() & (Bitboard{1} << hole))
                        ASSERT_EQ(eligible & CompetitionGeometry::neighbour_masks[hole], flips);
                    opportunities += std::popcount(flips);
                    targets |= flips;
                }
                const auto potential = capture_potential(board, attacker);
                ASSERT_EQ(potential.total_opportunities, opportunities);
                ASSERT_EQ(potential.distinct_stones, std::popcount(targets));
            }
            if (board.is_terminal())
                break;
            const auto move = player.choose_move(board, turn, {}).move.value();
            turn = board.play_unchecked(turn, move);
        }
    }
}

TEST(CapturesTest, MoveOrderingGroupsMatchSimultaneousFlipsFromZeroThroughSix) {
    constexpr std::uint8_t center = 18;
    const auto ring = CompetitionGeometry::neighbour_masks[center];
    const auto outside = valid_cell_mask & ~(ring | (Bitboard{1} << center));
    for (Bitboard enemies = ring;; enemies = (enemies - 1) & ring) {
        const auto board = Board<>::from_stones(outside, enemies).value();
        for (auto side : {Side::first, Side::second}) {
            const auto groups =
                detail::group_by_capture_count(board, detail::capture_targets(board, side));
            const auto legal = board.legal_moves();
            Bitboard grouped = 0;
            for (int count = 0; count <= 6; ++count) {
                const auto group = groups[count ? detail::killer_group + count : 0];
                EXPECT_EQ(grouped & group, 0u);
                grouped |= group;
                auto moves = group;
                while (moves) {
                    const Move move{static_cast<std::uint8_t>(detail::pop_lowest_hole(moves))};
                    EXPECT_EQ(std::popcount(board.captures(side, move)), count);
                }
            }
            EXPECT_EQ(grouped, legal);
        }
        if (enemies == 0)
            break;
    }
}

TEST(MultiCaptureThreatsTest, DistinguishesLargestCaptureFromNumberOfPlacements) {
    const auto attackers = stones({5, 6, 7, 16, 23});
    const auto defenders = stones({11, 12, 17});
    for (Side side : {Side::first, Side::second}) {
        const auto board = (side == Side::first ? Board<>::from_stones(attackers, defenders)
                                                : Board<>::from_stones(defenders, attackers))
                               .value();
        // Hole 10 flips 11 and 17. Hole 18 also flips 12.
        const auto threats = multi_capture_threats(board, side);
        EXPECT_EQ(threats.largest_capture, 3);
        EXPECT_EQ(threats.multi_capture_moves, 2);
    }
}

TEST(MultiCaptureThreatsTest, NewlyFlippedStoneCannotCreateASecondCapture) {
    const auto board = Board<>::from_stones(stones({5, 6}), stones({11, 12})).value();
    // At 18, flipping 11 cannot supply the third neighbour for flipping 12.
    const auto threats = multi_capture_threats(board, Side::first);
    EXPECT_EQ(threats.largest_capture, 1);
    EXPECT_EQ(threats.multi_capture_moves, 0);
}

TEST(MultiCaptureThreatsTest, NoCapturingPlacementGivesZeroForBothMeasures) {
    const auto threats = multi_capture_threats(Board<HexGeometry<1>>{}, Side::first);
    EXPECT_EQ(threats.largest_capture, 0);
    EXPECT_EQ(threats.multi_capture_moves, 0);
}

} // namespace
} // namespace pretahovana
