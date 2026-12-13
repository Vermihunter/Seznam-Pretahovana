#include <training/dataset/training_sample.hpp>

#include <gtest/gtest.h>

#include <limits>

namespace pretahovana::training {
namespace {

using Geometry = HexGeometry<1>;
using Sample = TrainingSample<Geometry>;

TEST(TrainingSampleTest, RecordsRelativeMasksAndSharesProvenanceAcrossPlies) {
    GameMetadata<Geometry> game{.game_id = 42,
                                .opening_group = 7,
                                .seed = 123,
                                .teacher = "neural-mcts",
                                .model = "checkpoint-5",
                                .budget = {.simulations = 200, .nodes = 500, .move_time_ms = 80}};
    const auto board = Board<Geometry>::from_stones(1, 2).value();
    Sample::Policy policy{};
    policy[2] = 0.75F;
    policy[6] = 0.25F;

    const auto sample = Sample::pending(game, board, Side::second, policy);
    EXPECT_EQ(schema_version, 2);
    EXPECT_EQ(game.hole_count, 7);
    EXPECT_EQ(sample.game_id, game.game_id);
    EXPECT_EQ(sample.ply, 2);
    EXPECT_EQ(sample.own, 2u);
    EXPECT_EQ(sample.opponent, 1u);
    EXPECT_EQ(sample.policy, policy);
    EXPECT_FALSE(sample.value.has_value());
}

TEST(TrainingSampleTest, FinalValueUsesRecordedMoversPerspective) {
    GameMetadata<Geometry> game{};
    Sample::Policy policy{};
    policy[0] = 1;
    auto first = Sample::pending(game, {}, Side::first, policy);
    auto second = Sample::pending(game, {}, Side::second, policy);
    EXPECT_THROW(first.finalize(Board<Geometry>{}), std::invalid_argument);
    EXPECT_FALSE(first.value.has_value());

    const auto final_board = Board<Geometry>::from_stones(0b0001111, 0b1110000).value();
    first.finalize(final_board);
    second.finalize(final_board);
    EXPECT_FLOAT_EQ(first.value.value(), 1.0F / 7);
    EXPECT_FLOAT_EQ(second.value.value(), -1.0F / 7);
}

TEST(TrainingSampleTest, EveryCompetitionStoneSplitGivesOppositeRewardsForTheTwoMovers) {
    constexpr int holes = CompetitionGeometry::board_size;
    TrainingSample<>::Policy policy{};
    policy[0] = 1;
    for (int first_count = 0; first_count <= holes; ++first_count) {
        SCOPED_TRACE(first_count);
        const Bitboard first_stones = (Bitboard{1} << first_count) - 1;
        const auto final_board =
            Board<>::from_stones(first_stones, CompetitionGeometry::valid_cell_mask ^ first_stones)
                .value();
        const int second_count = holes - first_count;
        const float margin = static_cast<float>(first_count - second_count) / holes;

        // Both samples have the same ply. Only the recorded mover determines the sign.
        auto first = TrainingSample<>::pending({}, {}, Side::first, policy);
        auto second = TrainingSample<>::pending({}, {}, Side::second, policy);
        first.finalize(final_board);
        second.finalize(final_board);
        EXPECT_FLOAT_EQ(first.value.value(), margin);
        EXPECT_FLOAT_EQ(second.value.value(), -margin);
    }
}

TEST(TrainingSampleTest, InvalidRecordedMoverCannotReceiveATerminalReward) {
    Sample::Policy policy{};
    policy[0] = 1;
    auto sample = Sample::pending({}, {}, Side::first, policy);
    sample.to_move = static_cast<Side>(2);
    const auto full = Board<Geometry>::from_stones(Geometry::valid_cell_mask, 0).value();
    EXPECT_THROW(sample.finalize(full), std::invalid_argument);
    EXPECT_FALSE(sample.value);
}

TEST(TrainingSampleTest, RejectsInvalidPolicyAndPositionsWithoutAMove) {
    const auto board = Board<Geometry>::from_stones(1, 0).value();
    const GameMetadata<Geometry> game{};
    Sample::Policy policy{};
    for (float invalid : {-0.2F, 0.5F, 1.2F, std::numeric_limits<float>::quiet_NaN()}) {
        policy[1] = invalid;
        EXPECT_THROW(Sample::pending(game, board, Side::first, policy), std::invalid_argument);
    }
    policy[1] = 0;
    policy[0] = 1;
    EXPECT_THROW(Sample::pending(game, board, Side::first, policy), std::invalid_argument);
    policy[0] = 0;
    const auto full = Board<Geometry>::from_stones(Geometry::valid_cell_mask, 0).value();
    EXPECT_THROW(Sample::pending(game, full, Side::first, policy), std::invalid_argument);
}

TEST(TrainingSampleTest, ValidatesDecodedMasksPlyAndValue) {
    using Large = HexGeometry<4>;
    using LargeSample = TrainingSample<Large>;
    const Bitboard last = Bitboard{1} << (Large::board_size - 1);
    const auto board = Board<Large>::from_stones(last, 0).value();
    LargeSample::Policy policy{};
    policy[0] = 1;
    auto sample = LargeSample::pending({}, board, Side::first, policy);
    EXPECT_EQ(sample.own, last);
    for (float valid : {-1.0F, 0.0F, 1.0F}) {
        sample.value = valid;
        EXPECT_NO_THROW(sample.validate());
    }
    for (float invalid : {-1.01F, 1.01F, std::numeric_limits<float>::quiet_NaN()}) {
        sample.value = invalid;
        EXPECT_THROW(sample.validate(), std::invalid_argument);
    }
    sample.value.reset();
    sample.opponent = last;
    EXPECT_THROW(sample.validate(), std::invalid_argument);
    sample.opponent = 0;
    sample.own = last << 1;
    EXPECT_THROW(sample.validate(), std::invalid_argument);
    sample.own = last;
    ++sample.ply;
    EXPECT_THROW(sample.validate(), std::invalid_argument);
}

} // namespace
} // namespace pretahovana::training
