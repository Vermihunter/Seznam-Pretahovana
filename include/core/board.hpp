#pragma once

#include <core/types.hpp>

#include <bit>

#include <optional>

namespace pretahovana {

template<class Geometry = CompetitionGeometry>
class Board {
public:
    // Create an empty board.
    constexpr Board() = default;

    // Build a position from two masks, returning nullopt for overlapping or off-board stones.
    static constexpr std::optional<Board> from_stones(Bitboard first, Bitboard second) {
        const Bitboard occupied = first | second;
        if ((first & second) != 0 || (occupied & ~Geometry::valid_cell_mask) != 0) {
            return std::nullopt;
        }
        return Board(first, second);
    }

    // Return the holes occupied by the first player.
    constexpr Bitboard first_stones() const { return first_; }

    // Return the holes occupied by the second player.
    constexpr Bitboard second_stones() const { return second_; }

    // Return the holes occupied by either player.
    constexpr Bitboard occupancy() const { return first_ | second_; }

    // Return the empty holes available for placement.
    constexpr Bitboard legal_moves() const { return Geometry::valid_cell_mask & ~occupancy(); }

    // The game ends when every playable hole is occupied.
    constexpr bool is_terminal() const { return legal_moves() == 0; }

    // Count the stones currently owned by the given side.
    constexpr int stone_count(Side side) const {
        return std::popcount(side == Side::first ? first_ : second_);
    }

    // Stones with no empty neighbour keep their colour for the rest of the game.
    // Other stones may also be safe, depending on which captures are possible.
    constexpr Bitboard permanent_stones(Side side) const {
        Bitboard stones = side == Side::first ? first_ : second_;
        for (Bitboard empty = legal_moves(); empty && stones; empty &= empty - 1) {
            stones &= ~Geometry::neighbour_masks[std::countr_zero(empty)];
        }
        return stones;
    }

    // Return this side's stones that the opponent could flip on their next placement.
    constexpr Bitboard vulnerable_stones(Side side) const {
        Bitboard stones = side == Side::first ? first_ : second_;
        const Bitboard opponent = side == Side::first ? second_ : first_;
        const Bitboard empty = legal_moves();
        Bitboard vulnerable = 0;
        for (; stones; stones &= stones - 1) {
            const int hole = std::countr_zero(stones);
            const Bitboard neighbours = Geometry::neighbour_masks[hole];
            if ((neighbours & empty) && can_flip_from_adjacent_hole(neighbours, opponent)) {
                vulnerable |= Bitboard{1} << hole;
            }
        }
        return vulnerable;
    }

    // Return the given side's stone count minus its opponent's, at any point in the game.
    constexpr int score(Side side) const {
        const int difference = stone_count(Side::first) - stone_count(Side::second);
        return side == Side::first ? difference : -difference;
    }

    // Return the opponent stones this move would flip, or zero for an illegal move.
    constexpr Bitboard captures(Side side, Move move) const {
        return is_legal(move) ? captures_unchecked(side, move) : 0;
    }

    // Empty holes where placing one stone would flip at least one adjacent opponent.
    constexpr Bitboard capturing_moves(Side side) const {
        const Bitboard friendly = side == Side::first ? first_ : second_;
        Bitboard enemies = side == Side::first ? second_ : first_;
        Bitboard placements = 0;
        for (; enemies; enemies &= enemies - 1) {
            const auto neighbours = Geometry::neighbour_masks[std::countr_zero(enemies)];
            if (can_flip_from_adjacent_hole(neighbours, friendly)) placements |= neighbours;
        }
        return placements & legal_moves();
    }

    // Apply a legal move and return the side to play next. Invalid moves leave the board unchanged.
    constexpr std::optional<Side> play(Side side, Move move) {
        if (!is_legal(move)) {
            return std::nullopt;
        }
        return play_unchecked(side, move);
    }

    // Place the stone, flip captures, and return the next side.
    // Precondition: move.hole is in range and empty on this board (a bit in legal_moves()).
    constexpr Side play_unchecked(Side side, Move move) {
        const Bitboard flipped = captures_unchecked(side, move);
        const Bitboard gained = flipped | (Bitboard{1} << move.hole);
        if (side == Side::first) {
            first_ |= gained;
            second_ &= ~flipped;
            return Side::second;
        }
        second_ |= gained;
        first_ &= ~flipped;
        return Side::first;
    }

private:
    // Check whether the destination is on the board and empty.
    constexpr bool is_legal(Move move) const {
        return move.hole < Geometry::board_size && (legal_moves() & (Bitboard{1} << move.hole)) != 0;
    }

    // Placing next to the target supplies the third friendly neighbour.
    static constexpr bool can_flip_from_adjacent_hole(Bitboard neighbours, Bitboard friendly) {
        return std::popcount(neighbours & friendly) >= 2;
    }

    // For a legal placement, collect all flips using the same pre-flip position.
    constexpr Bitboard captures_unchecked(Side side, Move move) const {
        const Bitboard friendly = side == Side::first ? first_ : second_;
        const Bitboard enemy = side == Side::first ? second_ : first_;
        Bitboard candidates = Geometry::neighbour_masks[move.hole] & enemy;
        Bitboard result = 0;
        while (candidates != 0) {
            const int hole = std::countr_zero(candidates);
            if (can_flip_from_adjacent_hole(Geometry::neighbour_masks[hole], friendly)) {
                result |= Bitboard{1} << hole;
            }
            candidates &= candidates - 1;
        }
        return result;
    }

    // Store masks already validated by from_stones.
    constexpr Board(Bitboard first, Bitboard second) : first_(first), second_(second) {}

    Bitboard first_{};
    Bitboard second_{};
};

} // namespace pretahovana
