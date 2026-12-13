#include <core/board/board.hpp>

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstdlib>
#include <numeric>
#include <random>
#include <vector>

namespace pretahovana {
namespace {

enum class Cell { empty, first, second };

// Draw the rows centered on x=0 with two units between holes in the same row.
// Across consecutive rows, adjacent holes are displaced by one horizontal unit.
std::vector<std::vector<int>> reference_neighbours(int radius) {
    struct Point {
        int x, y;
    };
    std::vector<Point> points;
    for (int y = -radius; y <= radius; ++y) {
        const int width = 2 * radius + 1 - std::abs(y);
        for (int col = 0; col < width; ++col) {
            points.push_back({2 * col - (width - 1), y});
        }
    }

    std::vector<std::vector<int>> neighbours(points.size());
    for (std::size_t i = 0; i < points.size(); ++i) {
        for (std::size_t j = 0; j < points.size(); ++j) {
            const int dx = std::abs(points[i].x - points[j].x);
            const int dy = std::abs(points[i].y - points[j].y);
            if ((dy == 0 && dx == 2) || (dy == 1 && dx == 1)) {
                neighbours[i].push_back(static_cast<int>(j));
            }
        }
    }
    return neighbours;
}

template <std::size_t Size>
struct ReferenceBoard {
    std::array<Cell, Size> cells{};

    // The test supplies a vacant hole. Collect every flip before changing ownership.
    std::vector<int> play(Cell player, int hole, const std::vector<std::vector<int>>& neighbours) {
        cells[hole] = player;
        std::vector<int> flips;
        for (int candidate : neighbours[hole]) {
            if (cells[candidate] == Cell::empty || cells[candidate] == player) {
                continue;
            }
            const auto& around = neighbours[candidate];
            const auto friendly = std::count_if(around.begin(), around.end(),
                                                [&](int other) { return cells[other] == player; });
            if (friendly >= 3) {
                flips.push_back(candidate);
            }
        }
        for (int captured : flips) {
            cells[captured] = player;
        }
        return flips;
    }

    // Convert array state only at the comparison boundary.
    Bitboard mask(Cell value) const {
        Bitboard result = 0;
        for (std::size_t i = 0; i < Size; ++i) {
            if (cells[i] == value) {
                result |= Bitboard{1} << i;
            }
        }
        return result;
    }
};

template <int Radius, int Size>
void compare_games(int games) {
    const auto neighbours = reference_neighbours(Radius);
    ASSERT_EQ(neighbours.size(), Size);
    for (int seed = 0; seed < games; ++seed) {
        SCOPED_TRACE(testing::Message() << "radius=" << Radius << " seed=" << seed);
        Board<HexGeometry<Radius>> board;
        ReferenceBoard<Size> reference;
        // Every game fills each hole exactly once, so a permutation is a legal game.
        std::array<int, Size> moves;
        std::iota(moves.begin(), moves.end(), 0);
        std::mt19937 rng(seed);
        std::shuffle(moves.begin(), moves.end(), rng);

        ASSERT_EQ(board.legal_moves(), reference.mask(Cell::empty));
        for (int ply = 0; ply < Size; ++ply) {
            const int hole = moves[ply];
            SCOPED_TRACE(testing::Message() << "ply=" << ply + 1 << " hole=" << hole);
            const bool first = ply % 2 == 0;
            const Side side = first ? Side::first : Side::second;
            const Move move{static_cast<std::uint8_t>(hole)};
            Bitboard flips = 0;
            for (int captured :
                 reference.play(first ? Cell::first : Cell::second, hole, neighbours)) {
                flips |= Bitboard{1} << captured;
            }
            ASSERT_EQ(board.captures(side, move), flips);
            ASSERT_EQ(board.play(side, move), first ? Side::second : Side::first);
            ASSERT_EQ(board.first_stones(), reference.mask(Cell::first));
            ASSERT_EQ(board.second_stones(), reference.mask(Cell::second));
            ASSERT_EQ(board.legal_moves(), reference.mask(Cell::empty));
            ASSERT_EQ(board.is_terminal(), ply + 1 == Size);
        }
        const int first = std::count(reference.cells.begin(), reference.cells.end(), Cell::first);
        const int second = Size - first;
        ASSERT_EQ(board.score(Side::first), first - second);
        ASSERT_EQ(board.score(Side::second), second - first);
    }
}

TEST(ReferenceEngineTest, CompetitionGamesMatchMoveByMove) {
    compare_games<3, 37>(3000);
}

TEST(ReferenceEngineTest, OtherBoardSizesMatchMoveByMove) {
    compare_games<1, 7>(100);
    compare_games<2, 19>(100);
    compare_games<4, 61>(100);
}

} // namespace
} // namespace pretahovana
