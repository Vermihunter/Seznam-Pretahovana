#include <search/alphabeta/position_key.hpp>

#include <gtest/gtest.h>

namespace pretahovana {
namespace {

TEST(PositionKeyTest, HashIsStableForAKnownCompetitionPosition) {
    constexpr auto board = Board<>::from_stones(0b0101, 0b1010).value();
    constexpr auto key = PositionKey::from(board, Side::first);
    EXPECT_EQ(key.hash(), 0x57c7ef2c12bdea64ULL);
}

TEST(PositionKeyTest, SwappingPlayersAndTurnPreservesTheRelativePosition) {
    const auto board = Board<>::from_stones(1, 6).value();
    const auto swapped = Board<>::from_stones(6, 1).value();
    const auto first = PositionKey::from(board, Side::first);
    const auto equivalent = PositionKey::from(swapped, Side::second);
    EXPECT_EQ(first, equivalent);
    EXPECT_EQ(first.hash(), equivalent.hash());

    const auto other_turn = PositionKey::from(board, Side::second);
    EXPECT_NE(first, other_turn);
    EXPECT_NE(first.hash(), other_turn.hash());
}

TEST(PositionKeyTest, IncludesBothMasksEvenAtTheHighestPlayableHole) {
    using LargeBoard = Board<HexGeometry<4>>;
    constexpr Bitboard high = Bitboard{1} << (HexGeometry<4>::board_size - 1);
    const auto original = PositionKey::from(LargeBoard::from_stones(1, 2).value(), Side::first);
    for (const auto& board : {LargeBoard::from_stones(1 | high, 2).value(),
                              LargeBoard::from_stones(1, 2 | high).value()}) {
        const auto changed = PositionKey::from(board, Side::first);
        EXPECT_NE(original, changed);
        EXPECT_NE(original.hash(), changed.hash());
    }
}

TEST(PositionKeyTest, IdenticalMasksOnDifferentHexGeometriesHaveDifferentKeys) {
    const auto small = PositionKey::from(Board<HexGeometry<1>>{}, Side::first);
    const auto competition = PositionKey::from(Board<>{}, Side::first);
    EXPECT_NE(small, competition);
    EXPECT_NE(small.hash(), competition.hash());
}

} // namespace
} // namespace pretahovana
