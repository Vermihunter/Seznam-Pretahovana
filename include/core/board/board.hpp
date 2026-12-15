#pragma once

#include <core/types.hpp>

#include <bit>
#include <optional>

namespace pretahovana {

namespace detail {

/// Placing next to the target supplies the third friendly neighbour.
constexpr bool can_flip_from_adjacent_hole(Bitboard neighbours, Bitboard friendly) {
    return std::popcount(neighbours & friendly) >= 2;
}

} // namespace detail

/// A position owns two disjoint stone masks containing only playable holes.
template <class Geometry = CompetitionGeometry>
class Board {
public:
    constexpr Board() = default;

    /// Build a position from two masks, returning nullopt for overlapping or off-board stones.
    static constexpr std::optional<Board> from_stones(Bitboard first, Bitboard second) {
        const Bitboard occupied = first | second;
        if ((first & second) != 0 || (occupied & ~Geometry::valid_cell_mask) != 0) {
            return std::nullopt;
        }
        return Board(first, second);
    }

    constexpr Bitboard first_stones() const {
        return first_;
    }

    constexpr Bitboard second_stones() const {
        return second_;
    }

    constexpr Bitboard occupancy() const {
        return first_ | second_;
    }

    /// Return the empty holes available for placement.
    constexpr Bitboard legal_moves() const {
        return Geometry::valid_cell_mask & ~occupancy();
    }

    /// The game ends when every playable hole is occupied.
    constexpr bool is_terminal() const {
        return legal_moves() == 0;
    }

    constexpr int stone_count(Side side) const {
        return std::popcount(stones_for(side));
    }

    /// Return the given side's stone count minus its opponent's, at any point in the game.
    constexpr int score(Side side) const {
        const int difference = stone_count(Side::first) - stone_count(Side::second);
        return side == Side::first ? difference : -difference;
    }

    /// Return the opponent stones this move would flip, or zero for an illegal move.
    constexpr Bitboard captures(Side side, Move move) const {
        return is_legal(move) ? captures_unchecked(side, move) : 0;
    }

    /// Empty holes where placing one stone would flip at least one adjacent opponent.
    constexpr Bitboard capturing_moves(Side side) const {
        const Bitboard friendly = stones_for(side);
        Bitboard enemies = side == Side::first ? second_ : first_;
        Bitboard placements = 0;
        while (enemies) {
            const auto neighbours = Geometry::neighbour_masks[detail::pop_lowest_hole(enemies)];
            if (detail::can_flip_from_adjacent_hole(neighbours, friendly))
                placements |= neighbours;
        }
        return placements & legal_moves();
    }

    /// Apply a legal move and return the side to play next. Invalid moves leave the board unchanged.
    constexpr std::optional<Side> play(Side side, Move move) {
        if (!is_legal(move)) {
            return std::nullopt;
        }
        return play_unchecked(side, move);
    }

    /// Place the stone, flip captures, and return the next side.
    /// @pre move.hole is in range and empty on this board (a bit in legal_moves()).
    constexpr Side play_unchecked(Side side, Move move) {
        return play_unchecked(side, move, captures_unchecked(side, move));
    }

    /// Apply a legal placement with the already computed set of simultaneous flips.
    constexpr Side play_unchecked(Side side, Move move, Bitboard flipped) {
        const Bitboard gained = flipped | (Bitboard{1} << move.hole);
        Bitboard& friendly = side == Side::first ? first_ : second_;
        Bitboard& enemy = side == Side::first ? second_ : first_;
        friendly |= gained;
        enemy &= ~flipped;
        return side == Side::first ? Side::second : Side::first;
    }

private:
    constexpr Bitboard stones_for(Side side) const {
        return side == Side::first ? first_ : second_;
    }

    constexpr bool is_legal(Move move) const {
        return move.hole < Geometry::board_size &&
               (legal_moves() & (Bitboard{1} << move.hole)) != 0;
    }

    // Captures are simultaneous. A flipped stone cannot help capture another on this turn.
    constexpr Bitboard captures_unchecked(Side side, Move move) const {
        const Bitboard friendly = stones_for(side);
        const Bitboard enemy = side == Side::first ? second_ : first_;
        Bitboard candidates = Geometry::neighbour_masks[move.hole] & enemy;
        Bitboard result = 0;
        while (candidates != 0) {
            const int hole = detail::pop_lowest_hole(candidates);
            if (detail::can_flip_from_adjacent_hole(Geometry::neighbour_masks[hole], friendly)) {
                result |= Bitboard{1} << hole;
            }
        }
        return result;
    }

    constexpr Board(Bitboard first, Bitboard second) : first_(first), second_(second) {}

    Bitboard first_{};
    Bitboard second_{};
};

} // namespace pretahovana
