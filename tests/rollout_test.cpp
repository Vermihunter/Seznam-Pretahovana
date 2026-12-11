#include <core/rollout.hpp>
#include <core/uniform_random_policy.hpp>
#include <core/random_player.hpp>
#include <gtest/gtest.h>

namespace pretahovana {
namespace {

constexpr auto keep_playing = [] { return false; };

TEST(RolloutTest, ReplaysASeededLegalGameFromTheLeafPlayersPerspective) {
    using Geometry = HexGeometry<1>;
    const auto leaf = Board<Geometry>::from_stones(1, 2).value();
    for (Side leaf_side : {Side::first, Side::second}) {
        for (std::uint32_t seed : {0u, 42u, 113u}) {
            auto reference = leaf;
            RandomPlayer<Geometry> player(seed);
            Side side = leaf_side;
            while (!reference.is_terminal()) {
                const auto move = player.choose_move(reference, side, {}).move.value();
                side = reference.play(side, move).value();
            }

            std::mt19937 rng(seed);
            EXPECT_EQ(rollout(leaf, leaf_side, UniformRandomPolicy{rng}, keep_playing), reference.score(leaf_side));
            EXPECT_EQ(leaf.first_stones(), 1u);
            EXPECT_EQ(leaf.second_stones(), 2u);
        }
    }
}

TEST(RolloutTest, UsesTheSuppliedPolicyOnEachPositionAndAlternatesSides) {
    using Geometry = HexGeometry<1>;
    const auto leaf = Board<Geometry>::from_stones(Geometry::valid_cell_mask ^ 3, 0).value();
    auto expected = leaf;
    expected.play(Side::second, Move{1});
    expected.play(Side::first, Move{0});

    int calls = 0;
    auto pick_move = [&](const Board<Geometry>& position, Side to_move) {
        ++calls;
        if (to_move == Side::second) {
            EXPECT_EQ(position.legal_moves(), 3u);
            return Move{1};
        }
        EXPECT_EQ(position.legal_moves(), 1u);
        return Move{0};
    };
    EXPECT_EQ(rollout(leaf, Side::second, pick_move, keep_playing), expected.score(Side::second));
    EXPECT_EQ(calls, 2);
}

TEST(RolloutTest, RejectsAnIllegalPolicyMove) {
    const auto leaf = Board<>::from_stones(1, 0).value();
    const auto occupied = [](const Board<>&, Side) { return Move{0}; };
    EXPECT_THROW(rollout(leaf, Side::first, occupied, keep_playing), std::logic_error);
}

TEST(RolloutTest, LastPlacementCountsBothCapturesForTheStartingPlayer) {
    const Bitboard empty = Bitboard{1} << 18;
    const Bitboard targets = (Bitboard{1} << 11) | (Bitboard{1} << 12);
    const auto leaf = Board<>::from_stones(targets, valid_cell_mask & ~(targets | empty)).value();
    std::mt19937 rng(7);
    EXPECT_EQ(rollout(leaf, Side::second, UniformRandomPolicy{rng}, keep_playing), board_size);
}

TEST(RolloutTest, ScoresATerminalLeafWithoutDrawingARandomMove) {
    using Geometry = HexGeometry<1>;
    const auto full = Board<Geometry>::from_stones(1, Geometry::valid_cell_mask ^ 1).value();
    std::mt19937 rng(7);
    const auto initial_rng = rng;
    EXPECT_EQ(rollout(full, Side::first, UniformRandomPolicy{rng}, keep_playing), -5);
    EXPECT_EQ(rollout(full, Side::second, UniformRandomPolicy{rng}, keep_playing), 5);
    EXPECT_EQ(rng, initial_rng);
}

TEST(RolloutTest, CancellationBeforeOrDuringPlayReturnsNoScore) {
    const Board<> leaf;
    std::mt19937 rng(12);
    const auto initial_rng = rng;
    EXPECT_FALSE(rollout(leaf, Side::first, UniformRandomPolicy{rng}, [] { return true; }));
    EXPECT_EQ(rng, initial_rng);

    // Cancel after the first move. A partially played board must never yield a score.
    auto after_one_move = initial_rng;
    random_move(leaf.legal_moves(), after_one_move);
    int checks = 0;
    EXPECT_FALSE(rollout(leaf, Side::first, UniformRandomPolicy{rng}, [&] { return ++checks == 2; }));
    EXPECT_EQ(rng, after_one_move);
}

} // namespace
} // namespace pretahovana
