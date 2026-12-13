#include <evaluation/material_evaluator.hpp>
#include <search/alphabeta/alpha_beta.hpp>
#include <search/alphabeta/move_history.hpp>

#include <gtest/gtest.h>

namespace pretahovana {
namespace {
constexpr Bitboard bit(int hole) {
    return Bitboard{1} << hole;
}

TEST(MoveHistoryTest, CountsRepeatedCutoffsOnlyForTheirSideAndSearch) {
    detail::MoveHistory first, second;
    first.record(Side::first, bit(5));
    first.record(Side::first, bit(2));
    first.record(Side::first, bit(5));
    EXPECT_EQ(first.levels(Side::first)[0], bit(2) | bit(5));
    EXPECT_EQ(first.levels(Side::first)[1], bit(5));
    EXPECT_EQ(first.levels(Side::first)[2], 0u);
    EXPECT_EQ(first.levels(Side::second)[0], 0u);
    EXPECT_EQ(second.levels(Side::first)[0], 0u);
}

TEST(MoveHistoryTest, FrequentMovesStayBoundedAndUnusedMovesAgeOut) {
    detail::MoveHistory history;
    for (int i = 0; i < 10; ++i)
        history.record(Side::first, bit(4));
    for (int i = 0; i < 1000; ++i)
        history.record(Side::first, bit(5));
    EXPECT_EQ(history.levels(Side::first).back(), bit(5));
    EXPECT_EQ(history.levels(Side::first).front(), bit(5));
}

TEST(MoveHistoryTest, SearchRewardsQuietCutoffsAndSkipsCaptures) {
    using Geometry = HexGeometry<1>;
    using SmallBoard = Board<Geometry>;
    const MaterialEvaluator<Geometry> evaluator;
    detail::SearchContext context{{}, nullptr};
    std::array<detail::SearchPly, 2> plies{};

    const auto board = SmallBoard::from_stones(bit(1) | bit(3), bit(4)).value();
    detail::alpha_beta_search(board, Side::first, 1, evaluator, -7, 4, context, {}, plies);
    EXPECT_EQ(context.cutoffs, 1u);
    EXPECT_EQ(context.history.levels(Side::first).front(), 0u);

    detail::alpha_beta_search(SmallBoard{}, Side::first, 1, evaluator, -7, 1, context, {}, plies);
    EXPECT_EQ(context.cutoffs, 2u);
    EXPECT_EQ(context.history.levels(Side::first).front(), bit(0));
    EXPECT_EQ(context.history.levels(Side::second).front(), 0u);
}

TEST(MoveHistoryTest, SearchesLegalQuietMovesByHistoryAfterPriorityMoves) {
    using Geometry = HexGeometry<1>;
    using SmallBoard = Board<Geometry>;
    const auto board = SmallBoard::from_stones(bit(1) | bit(3), bit(4)).value();
    struct Trace final : IEvaluator<Geometry> {
        explicit Trace(Bitboard legal) : legal(legal) {}
        Bitboard legal;
        mutable std::vector<int> holes;
        int estimate_for_first(const SmallBoard& child) const override {
            holes.push_back(std::countr_zero(child.occupancy() & legal));
            return child.score(Side::first);
        }
    } trace(board.legal_moves());
    detail::SearchContext context{{}, nullptr};
    // Hole 1 is occupied, 6 captures, and 2 is already a killer.
    for (int hole : {1, 6, 2, 5, 5})
        context.history.record(Side::first, bit(hole));
    std::array<detail::SearchPly, 2> plies{};
    plies[0].remember_cutoff(bit(2));
    detail::alpha_beta_search(board, Side::first, 1, trace, -7, 7, context, {}, plies);
    EXPECT_EQ(trace.holes, (std::vector<int>{6, 2, 5, 0}));
}
} // namespace
} // namespace pretahovana
