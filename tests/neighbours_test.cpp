#include <core/geometry/neighbours.hpp>

#include <gtest/gtest.h>

#include <bit>
#include <initializer_list>
#include <iterator>

namespace pretahovana {
namespace {

constexpr Bitboard mask_of(std::initializer_list<int> holes) {
    Bitboard mask = 0;
    for (int hole : holes) {
        mask |= Bitboard{1} << hole;
    }
    return mask;
}

// Snapshot of https://pretahovana.prcek.io/rules in hole-index order.
constexpr std::initializer_list<int> official_neighbours[] = {
    {1, 4, 5},                // hole 0
    {0, 2, 5, 6},             // hole 1
    {1, 3, 6, 7},             // hole 2
    {2, 7, 8},                // hole 3
    {0, 5, 9, 10},            // hole 4
    {0, 1, 4, 6, 10, 11},     // hole 5
    {1, 2, 5, 7, 11, 12},     // hole 6
    {2, 3, 6, 8, 12, 13},     // hole 7
    {3, 7, 13, 14},           // hole 8
    {4, 10, 15, 16},          // hole 9
    {4, 5, 9, 11, 16, 17},    // hole 10
    {5, 6, 10, 12, 17, 18},   // hole 11
    {6, 7, 11, 13, 18, 19},   // hole 12
    {7, 8, 12, 14, 19, 20},   // hole 13
    {8, 13, 20, 21},          // hole 14
    {9, 16, 22},              // hole 15
    {9, 10, 15, 17, 22, 23},  // hole 16
    {10, 11, 16, 18, 23, 24}, // hole 17
    {11, 12, 17, 19, 24, 25}, // hole 18
    {12, 13, 18, 20, 25, 26}, // hole 19
    {13, 14, 19, 21, 26, 27}, // hole 20
    {14, 20, 27},             // hole 21
    {15, 16, 23, 28},         // hole 22
    {16, 17, 22, 24, 28, 29}, // hole 23
    {17, 18, 23, 25, 29, 30}, // hole 24
    {18, 19, 24, 26, 30, 31}, // hole 25
    {19, 20, 25, 27, 31, 32}, // hole 26
    {20, 21, 26, 32},         // hole 27
    {22, 23, 29, 33},         // hole 28
    {23, 24, 28, 30, 33, 34}, // hole 29
    {24, 25, 29, 31, 34, 35}, // hole 30
    {25, 26, 30, 32, 35, 36}, // hole 31
    {26, 27, 31, 36},         // hole 32
    {28, 29, 34},             // hole 33
    {29, 30, 33, 35},         // hole 34
    {30, 31, 34, 36},         // hole 35
    {31, 32, 35},             // hole 36
};
static_assert(std::size(official_neighbours) == board_size);

TEST(NeighbourMasksTest, MatchesOfficialNeighboursForEveryHole) {
    for (int hole = 0; hole < board_size; ++hole) {
        EXPECT_EQ(neighbour_masks[hole], mask_of(official_neighbours[hole])) << "hole " << hole;
    }
}

TEST(NeighbourMasksTest, MatchesOfficialNeighbourCountForEveryHole) {
    for (int hole = 0; hole < board_size; ++hole) {
        EXPECT_EQ(std::popcount(neighbour_masks[hole]), official_neighbours[hole].size())
            << "hole " << hole;
    }
}

TEST(NeighbourMasksTest, ContainsOnlyDistinctBoardCellsWithReciprocalAdjacency) {
    for (int hole = 0; hole < board_size; ++hole) {
        const Bitboard mask = neighbour_masks[hole];
        EXPECT_EQ(mask & ~valid_cell_mask, 0u);
        EXPECT_EQ(mask & (Bitboard{1} << hole), 0u);
        for (int other = 0; other < board_size; ++other) {
            const bool forward = (mask & (Bitboard{1} << other)) != 0;
            const bool reverse = (neighbour_masks[other] & (Bitboard{1} << hole)) != 0;
            EXPECT_EQ(forward, reverse) << "holes " << hole << " and " << other;
        }
    }
}

} // namespace
} // namespace pretahovana
