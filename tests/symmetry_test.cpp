#include <core/geometry/hex_symmetry.hpp>
#include <search/alphabeta/symmetry_transposition_table.hpp>
#include <training/dataset/symmetry_augmentation.hpp>

#include <gtest/gtest.h>

#include <set>

namespace pretahovana {
namespace {

template <class Geometry>
void check_permutations() {
    const auto& symmetries = HexSymmetry<Geometry>::all();
    ASSERT_EQ(symmetries.size(), 12u);
    std::set<std::array<std::uint8_t, Geometry::board_size>> distinct;
    for (const auto& symmetry : symmetries) {
        Bitboard destinations = 0;
        std::array<std::uint8_t, Geometry::board_size> mapping{};
        for (std::uint8_t i = 0; i < Geometry::board_size; ++i) {
            const Move mapped = symmetry.transform(Move{i});
            ASSERT_LT(mapped.hole, Geometry::board_size);
            EXPECT_EQ(symmetry.inverse_transform(mapped), Move{i});
            mapping[i] = mapped.hole;
            destinations |= Bitboard{1} << mapped.hole;
            EXPECT_EQ(symmetry.transform(Geometry::neighbour_masks[i]),
                      Geometry::neighbour_masks[mapped.hole]);
            EXPECT_EQ(symmetries.front().transform(Move{i}), Move{i});
        }
        EXPECT_EQ(destinations, Geometry::valid_cell_mask);
        EXPECT_TRUE(distinct.insert(mapping).second);
    }
}

TEST(HexSymmetryTest, AllTwelveAreDistinctBijectionsAndPreserveEveryNeighbourhood) {
    check_permutations<HexGeometry<1>>();
    check_permutations<HexGeometry<2>>();
    check_permutations<CompetitionGeometry>();
    check_permutations<HexGeometry<4>>();
}

TEST(HexSymmetryTest, RotationCyclesTheSixDirectionsAndReflectionExchangesAxialCoordinates) {
    using G = CompetitionGeometry;
    const auto& symmetries = HexSymmetry<G>::all();
    const Move east{static_cast<std::uint8_t>(*G::to_hole({1, 0}))};
    const std::array<Axial, 6> directions{{{1, 0}, {0, 1}, {-1, 1}, {-1, 0}, {0, -1}, {1, -1}}};
    for (std::size_t i = 0; i < directions.size(); ++i) {
        EXPECT_EQ(G::to_axial(symmetries[i].transform(east).hole), directions[i]);
    }
    const Move off_axis{static_cast<std::uint8_t>(*G::to_hole({2, -1}))};
    EXPECT_EQ(G::to_axial(symmetries[6].transform(off_axis).hole), (Axial{-1, 2}));
}

TEST(HexSymmetryTest, PlayingThenTransformingAgreesWithTransformingThenPlaying) {
    // At hole 18, first flips both 11 and 12 on this board.
    const Bitboard first = (1ULL << 1) | (1ULL << 4) | (1ULL << 5) | (1ULL << 6) | (1ULL << 7);
    const Bitboard second = 1 | (1ULL << 11) | (1ULL << 12);
    const auto board = Board<>::from_stones(first, second).value();
    ASSERT_EQ(std::popcount(board.captures(Side::first, Move{18})), 2);
    for (const auto& symmetry : HexSymmetry<>::all()) {
        const auto mapped =
            Board<>::from_stones(symmetry.transform(first), symmetry.transform(second)).value();
        EXPECT_EQ(mapped.legal_moves(), symmetry.transform(board.legal_moves()));
        for (Side side : {Side::first, Side::second}) {
            for (std::uint8_t i = 0; i < board_size; ++i) {
                auto original_after = board;
                auto mapped_after = mapped;
                EXPECT_EQ(original_after.play(side, Move{i}),
                          mapped_after.play(side, symmetry.transform(Move{i})));
                EXPECT_EQ(mapped_after.first_stones(),
                          symmetry.transform(original_after.first_stones()));
                EXPECT_EQ(mapped_after.second_stones(),
                          symmetry.transform(original_after.second_stones()));
            }
        }
    }
}

TEST(SymmetryTableTest, ReusesBoundsAndTheOnlyWinningMoveInEveryOrientation) {
    using G = HexGeometry<1>;
    // Two empty holes. Playing 2 wins 4–3; playing 3 loses 3–4.
    const PositionKey key{0b0010011, 0b1100000, G::board_size};
    SymmetryTranspositionTable<G> table(TranspositionTable::bytes_per_slot);
    for (auto bound : {ScoreBound::exact, ScoreBound::lower, ScoreBound::upper}) {
        table.store({key, 2, bound, 1, Move{2}});
        for (const auto& symmetry : HexSymmetry<G>::all()) {
            const PositionKey image{symmetry.transform(key.own), symmetry.transform(key.opponent),
                                    G::board_size};
            const auto hit = table.lookup(image);
            ASSERT_TRUE(hit);
            EXPECT_EQ(hit->key, image);
            EXPECT_EQ(hit->depth, 2);
            EXPECT_EQ(hit->bound, bound);
            EXPECT_EQ(hit->score, 1);
            EXPECT_EQ(hit->best_move, symmetry.transform(Move{2}));
        }
    }
    EXPECT_FALSE(table.lookup({key.opponent, key.own, G::board_size}));
    table.store({key, 2, ScoreBound::upper, -1, std::nullopt});
    const auto hit = table.lookup(key);
    ASSERT_TRUE(hit);
    EXPECT_FALSE(hit->best_move);
}

TEST(SymmetryTableTest, EquivalentNeighboursRemainLegalWhenTwoOrientationsTie) {
    using G = HexGeometry<1>;
    // The corner at 0 and center at 3 share a reflection axis. Either adjacent
    // empty corner is an equivalent reply.
    const PositionKey key{1, 1 << 3, G::board_size};
    SymmetryTranspositionTable<G> table(TranspositionTable::bytes_per_slot);
    table.store({key, 1, ScoreBound::exact, 1, Move{1}});
    for (const auto& symmetry : HexSymmetry<G>::all()) {
        const PositionKey image{symmetry.transform(key.own), symmetry.transform(key.opponent),
                                G::board_size};
        const auto hit = table.lookup(image);
        ASSERT_TRUE(hit && hit->best_move);
        const auto reply = Bitboard{1} << hit->best_move->hole;
        EXPECT_EQ(reply & (image.own | image.opponent), 0u);
        EXPECT_NE(reply & G::neighbour_masks[std::countr_zero(image.own)], 0u);
    }
}

TEST(SymmetryTableTest, BothSidesMustMatchUnderTheSameTransformation) {
    using G = HexGeometry<1>;
    SymmetryTranspositionTable<G> table(TranspositionTable::bytes_per_slot);
    // Both positions have one corner per player. Adjacent and opposite corners
    // cannot map to one another, even though each player's mask alone can.
    table.store({{1, 1 << 1, G::board_size}, 1, ScoreBound::exact, 1, Move{3}});
    EXPECT_FALSE(table.lookup({1, 1 << 6, G::board_size}));
}

TEST(SymmetryTableTest, MatchesMasksAcrossBytesOnTheLargestSupportedBoard) {
    using G = HexGeometry<4>;
    const PositionKey key{(1ULL << 60) | (1ULL << 48) | (1ULL << 11), (1ULL << 28) | 1,
                          G::board_size};
    SymmetryTranspositionTable<G> table(TranspositionTable::bytes_per_slot);
    table.store({key, 1, ScoreBound::exact, 1, Move{57}});
    for (const auto& symmetry : HexSymmetry<G>::all()) {
        const auto hit = table.lookup(
            {symmetry.transform(key.own), symmetry.transform(key.opponent), G::board_size});
        ASSERT_TRUE(hit);
        EXPECT_EQ(hit->best_move, symmetry.transform(Move{57}));
    }
}

training::TrainingSample<> example_sample() {
    using Sample = training::TrainingSample<>;
    const auto board = Board<>::from_stones(1ULL << 36, 1ULL << 4).value();
    Sample::Policy policy{};
    policy[1] = 0.125F;
    policy[15] = 0.75F;
    policy[22] = 0.125F;
    return Sample::pending({.game_id = 17}, board, Side::second, policy);
}

TEST(SymmetryAugmentationTest, MapsPolicyWithBothRelativeMasksAndPreservesOutcomeAndIdentity) {
    auto sample = example_sample();
    for (const auto& symmetry : HexSymmetry<>::all()) {
        sample.value.reset();
        EXPECT_FALSE(training::transform_sample(sample, symmetry).value);
        sample.value = -9.0F / board_size;
        const auto result = training::transform_sample(sample, symmetry);
        EXPECT_NO_THROW(result.validate());
        EXPECT_EQ(result.game_id, sample.game_id);
        EXPECT_EQ(result.ply, sample.ply);
        EXPECT_EQ(result.to_move, sample.to_move);
        EXPECT_EQ(result.value, sample.value);
        EXPECT_EQ(result.own, symmetry.transform(sample.own));
        EXPECT_EQ(result.opponent, symmetry.transform(sample.opponent));
        for (std::uint8_t i = 0; i < board_size; ++i) {
            EXPECT_EQ(result.policy[symmetry.transform(Move{i}).hole], sample.policy[i]);
        }
    }
}

TEST(SymmetryAugmentationTest, SeededDrawsReproduceTheSameSequenceOfOrientations) {
    const auto sample = example_sample();
    std::mt19937 rng(37), replay(37);
    std::set<std::pair<Bitboard, Bitboard>> observed;
    for (int i = 0; i < 256; ++i) {
        const auto a = training::augment_sample(sample, rng);
        const auto b = training::augment_sample(sample, replay);
        EXPECT_EQ(a.own, b.own);
        EXPECT_EQ(a.opponent, b.opponent);
        EXPECT_EQ(a.policy, b.policy);
        observed.emplace(a.own, a.opponent);
    }
    EXPECT_EQ(observed.size(), 12u);
}
} // namespace
} // namespace pretahovana
