#include <players/classical/random_player.hpp>
#include <search/mcts/capture_gain_policy.hpp>
#include <search/mcts/rollout.hpp>
#include <search/mcts/uniform_random_policy.hpp>

#include <gtest/gtest.h>

#include <limits>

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
            EXPECT_EQ(rollout(leaf, leaf_side, UniformRandomPolicy{rng}, keep_playing),
                      static_cast<double>(reference.score(leaf_side)) / Geometry::board_size);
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
    EXPECT_EQ(rollout(leaf, Side::second, pick_move, keep_playing),
              static_cast<double>(expected.score(Side::second)) / Geometry::board_size);
    EXPECT_EQ(calls, 2);
}

TEST(RolloutTest, DelegatesTerminalScoringWithTheStartingSidesPerspective) {
    using Geometry = HexGeometry<1>;
    const auto leaf = Board<Geometry>::from_stones(Geometry::valid_cell_mask ^ 1, 0).value();
    std::mt19937 rng(7);
    int calls = 0;
    const auto reward = [&](const Board<Geometry>& final, Side perspective) {
        ++calls;
        EXPECT_TRUE(final.is_terminal());
        EXPECT_EQ(perspective, Side::second);
        return -0.25;
    };
    EXPECT_FALSE(rollout(
        leaf, Side::second, UniformRandomPolicy{rng}, [] { return true; }, reward));
    EXPECT_EQ(calls, 0);
    EXPECT_EQ(rollout(leaf, Side::second, UniformRandomPolicy{rng}, keep_playing, reward), -0.25);
    EXPECT_EQ(calls, 1);
}

TEST(RolloutTest, RejectsRewardsOutsideTheMctsValueContract) {
    const auto full = Board<>::from_stones(valid_cell_mask, 0).value();
    std::mt19937 rng(7);
    for (double value : {-1.01, 1.01, std::numeric_limits<double>::quiet_NaN()}) {
        auto reward = [value](const Board<>&, Side) { return value; };
        EXPECT_THROW(rollout(full, Side::first, UniformRandomPolicy{rng}, keep_playing, reward),
                     std::logic_error);
    }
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
    EXPECT_EQ(rollout(leaf, Side::second, UniformRandomPolicy{rng}, keep_playing), 1.0);
}

TEST(RolloutTest, ScoresATerminalLeafWithoutDrawingARandomMove) {
    using Geometry = HexGeometry<1>;
    const auto full = Board<Geometry>::from_stones(1, Geometry::valid_cell_mask ^ 1).value();
    std::mt19937 rng(7);
    const auto initial_rng = rng;
    EXPECT_EQ(rollout(full, Side::first, UniformRandomPolicy{rng}, keep_playing), -5.0 / 7.0);
    EXPECT_EQ(rollout(full, Side::second, UniformRandomPolicy{rng}, keep_playing), 5.0 / 7.0);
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
    EXPECT_FALSE(
        rollout(leaf, Side::first, UniformRandomPolicy{rng}, [&] { return ++checks == 2; }));
    EXPECT_EQ(rng, after_one_move);
}

TEST(CaptureGainPolicyTest, PicksTheBestLegalCaptureForEitherSideWithSeededTies) {
    // First can capture both 11 and 12 at hole 18. Second can capture 6 from 1 or 2.
    const Bitboard first = (1ULL << 5) | (1ULL << 6) | (1ULL << 7);
    const Bitboard second = (1ULL << 11) | (1ULL << 12);
    const auto board = Board<>::from_stones(first, second).value();

    for (std::uint32_t seed : {0u, 42u, 113u}) {
        std::mt19937 rng(seed), reference_rng(seed);
        CaptureGainPolicy policy{rng};
        EXPECT_EQ(policy(board, Side::first, keep_playing), Move{18});
        std::mt19937 tie_rng(seed);
        EXPECT_EQ((CaptureGainPolicy{tie_rng})(board, Side::second, keep_playing),
                  random_move((1ULL << 1) | (1ULL << 2), reference_rng));
    }
}

TEST(CaptureGainPolicyTest, SamplesAllVacanciesWhenNoPlacementCaptures) {
    const auto board = Board<HexGeometry<1>>::from_stones(1, 2).value();
    std::mt19937 rng(31), reference_rng(31);
    EXPECT_EQ((CaptureGainPolicy{rng})(board, Side::first, keep_playing),
              random_move(board.legal_moves(), reference_rng));
}

TEST(CaptureGainPolicyTest, CancelingDuringMoveEvaluationDiscardsTheRollout) {
    const auto board = Board<>::from_stones((1ULL << 5) | (1ULL << 6), 1ULL << 11).value();
    std::mt19937 rng(19);
    const auto initial_rng = rng;
    int checks = 0;
    EXPECT_FALSE(
        rollout(board, Side::first, CaptureGainPolicy{rng}, [&] { return ++checks >= 4; }));
    EXPECT_EQ(rng, initial_rng);
}

} // namespace
} // namespace pretahovana
