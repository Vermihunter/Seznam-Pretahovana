#include <core/game/opening.hpp>

#include <gtest/gtest.h>

namespace pretahovana {
namespace {

template <class Geometry>
class OpeningTest : public testing::Test {};
using Geometries =
    testing::Types<HexGeometry<1>, HexGeometry<2>, CompetitionGeometry, HexGeometry<4>>;
TYPED_TEST_SUITE(OpeningTest, Geometries);

TYPED_TEST(OpeningTest, FourSavedMovesReplayToTheGeneratedPosition) {
    for (std::uint32_t seed = 0; seed < 100; ++seed) {
        SCOPED_TRACE(seed);
        const auto opening = generate_opening<TypeParam>(seed);
        ASSERT_EQ(opening.moves.size(), 4u);
        Board<TypeParam> replay;
        Side side = Side::first;
        for (Move move : opening.moves) {
            const auto next = replay.play(side, move);
            ASSERT_TRUE(next);
            side = *next;
        }
        EXPECT_EQ(side, Side::first);
        EXPECT_EQ(opening.board.first_stones(), replay.first_stones());
        EXPECT_EQ(opening.board.second_stones(), replay.second_stones());
    }
}

TEST(OpeningSeedTest, MatchesTheFrozenCompetitionOpening) {
    // First four moves of the v1 tuning fixture at seed 42.
    const std::array<Move, 4> expected{Move{13}, Move{29}, Move{35}, Move{6}};
    EXPECT_EQ(generate_opening(42).moves, expected);
}

TEST(OpeningSeedTest, SameSeedReproducesTheOrderedMoves) {
    const auto opening = generate_opening(42);
    EXPECT_EQ(opening.moves, generate_opening(42).moves);
    EXPECT_NE(opening.moves, generate_opening(123).moves);
}

} // namespace
} // namespace pretahovana
