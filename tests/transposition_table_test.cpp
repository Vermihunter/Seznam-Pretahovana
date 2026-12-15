#include <search/alphabeta/transposition_table.hpp>

#include <gtest/gtest.h>

#include <array>

namespace pretahovana {
namespace {
constexpr auto slot_bytes = TranspositionTable::bytes_per_slot;
constexpr auto first = PositionKey::from(Board<>::from_stones(1, 2).value(), Side::first);
constexpr auto second = PositionKey::from(Board<>::from_stones(1, 2).value(), Side::second);

TEST(TranspositionTableTest, StoresScoreDepthBoundAndOptionalMove) {
    TranspositionTable table(slot_bytes);
    EXPECT_FALSE(table.lookup(first));
    for (auto bound : {ScoreBound::exact, ScoreBound::lower, ScoreBound::upper}) {
        table.store({first, 4, bound, -3, Move{2}});
        const auto hit = table.lookup(first);
        ASSERT_TRUE(hit);
        EXPECT_EQ(hit->key, first);
        EXPECT_EQ(hit->depth, 4);
        EXPECT_EQ(hit->bound, bound);
        EXPECT_EQ(hit->score, -3);
        EXPECT_EQ(hit->best_move, Move{2});
    }
    table.store({first, 5, ScoreBound::exact, 7, std::nullopt});
    ASSERT_TRUE(table.lookup(first));
    EXPECT_FALSE(table.lookup(first)->best_move);
}

TEST(TranspositionTableTest, ComparesFullPositionEvenWhenHashesAreIdentical) {
    using LargeBoard = Board<HexGeometry<4>>;
    const auto empty = PositionKey::from(LargeBoard{}, Side::first);
    const auto collision =
        PositionKey::from(LargeBoard::from_stones(0x08d6aaf34b5613c0ULL, 2).value(), Side::first);
    ASSERT_NE(empty, collision);
    ASSERT_EQ(empty.hash(), collision.hash());
    TranspositionTable table(8 * slot_bytes);
    table.store({empty, 2, ScoreBound::lower, 3, Move{0}});
    EXPECT_FALSE(table.lookup(collision));
}

TEST(TranspositionTableTest, DepthPolicyKeepsDeeperEntriesAndReplacesOnTies) {
    TranspositionTable table(slot_bytes, TranspositionTable::Replacement::prefer_deeper);
    table.store({first, 5, ScoreBound::exact, 3, Move{2}});
    for (auto key : {first, second})
        table.store({key, 3, ScoreBound::upper, -1, Move{4}});
    ASSERT_TRUE(table.lookup(first));
    EXPECT_EQ(table.lookup(first)->score, 3);
    EXPECT_FALSE(table.lookup(second));

    table.store({second, 5, ScoreBound::upper, -1, Move{4}});
    EXPECT_FALSE(table.lookup(first));
    EXPECT_TRUE(table.lookup(second));
    table.store({first, 6, ScoreBound::exact, 4, Move{3}});
    EXPECT_TRUE(table.lookup(first));
    EXPECT_FALSE(table.lookup(second));
}

TEST(TranspositionTableTest, AlwaysReplaceAllowsAShallowerCollision) {
    TranspositionTable table(slot_bytes, TranspositionTable::Replacement::always);
    table.store({first, 5, ScoreBound::lower, 3, Move{2}});
    table.store({second, 1, ScoreBound::upper, -1, Move{3}});
    EXPECT_FALSE(table.lookup(first));
    EXPECT_TRUE(table.lookup(second));
}

TEST(TranspositionTableTest, ByteBudgetRoundsDownAndClearAllowsReuse) {
    TranspositionTable table(3 * slot_bytes - 1);
    EXPECT_EQ(table.slot_count(), 2u);
    table.store({first, 8, ScoreBound::exact, 3, Move{2}});
    ASSERT_TRUE(table.lookup(first));
    table.clear();
    EXPECT_FALSE(table.lookup(first));
    EXPECT_EQ(table.slot_count(), 2u);
    table.store({first, 1, ScoreBound::exact, 0, std::nullopt});
    EXPECT_TRUE(table.lookup(first));
}

TEST(TranspositionTableTest, ArbitraryCapacityUsesEverySlotAndErasesOnlyTheMatchingKey) {
    constexpr std::size_t count = 5;
    TranspositionTable table(count * slot_bytes);
    std::array<std::optional<PositionKey>, count> keys{};
    for (Bitboard stones = 0; stones < 64; ++stones) {
        const PositionKey key{stones, 0, board_size};
        keys[key.hash() % count] = key;
    }
    for (const auto& key : keys) {
        ASSERT_TRUE(key);
        table.store({*key, 7, ScoreBound::exact, -37, Move{36}});
    }
    for (const auto& key : keys) {
        ASSERT_TRUE(table.lookup(*key));
        table.erase(*key);
        EXPECT_FALSE(table.lookup(*key));
    }
}

TEST(TranspositionTableTest, LessThanOneSlotDisablesStorage) {
    for (auto bytes : {std::size_t{0}, slot_bytes - 1}) {
        TranspositionTable table(bytes);
        EXPECT_EQ(table.slot_count(), 0u);
        table.store({first, 4, ScoreBound::exact, 0, std::nullopt});
        table.clear();
        EXPECT_FALSE(table.lookup(first));
    }
}
} // namespace
} // namespace pretahovana
