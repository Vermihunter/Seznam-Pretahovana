#pragma once

#include <core/board/board.hpp>
#include <search/alphabeta/move_history.hpp>

#include <limits>
#include <span>

namespace pretahovana::detail {

// Search table and PV moves, captures, killers, then quiet moves by history score.
constexpr std::size_t killer_group = 1 + MoveHistory::Levels{}.size();
constexpr std::size_t pv_group = killer_group + 7;
constexpr std::size_t table_group = pv_group + 1;
using MoveGroups = std::array<Bitboard, table_group + 1>;

// Return the hinted move as a single bit, or zero if it is illegal.
inline Bitboard legal_move_bit(Move move, Bitboard legal) {
    // Reject an out-of-range hint before shifting the bit mask.
    if (move.hole >= std::numeric_limits<Bitboard>::digits) {
        return 0;
    }
    return legal & (Bitboard{1} << move.hole);
}

// Group capturing moves by the number of stones flipped and leave quiet moves in group zero.
template <class Geometry>
MoveGroups group_by_capture_count(const Board<Geometry>& board, Side side) {
    Bitboard captures = board.capturing_moves(side);
    MoveGroups groups{board.legal_moves() & ~captures};
    for (; captures; captures &= captures - 1) {
        const Move move{static_cast<std::uint8_t>(std::countr_zero(captures))};
        const int count = std::popcount(board.captures(side, move));
        groups[killer_group + count] |= Bitboard{1} << move.hole;
    }
    return groups;
}

// Build the priority groups for this position, including history, killers, and search hints.
template <class Geometry>
MoveGroups classical_move_groups(const Board<Geometry>& board, Side side, Bitboard remaining,
                                 bool full_window_root, const MoveHistory::Levels& history,
                                 Bitboard killers, std::span<const Move> hint,
                                 Bitboard table_move) {
    auto groups = full_window_root ? MoveGroups{remaining} : group_by_capture_count(board, side);

    // History and killers order quiet moves within the classical groups.
    for (std::size_t i = 0; i < history.size(); ++i) {
        groups[1 + i] = groups[0] & history[i];
    }
    groups[killer_group] = groups[0] & killers;
    if (!hint.empty()) {
        groups[pv_group] = legal_move_bit(hint.front(), remaining);
    }
    // The table move has priority over the previous iteration's line.
    groups[table_group] = table_move;
    return groups;
}

// Yields each legal move once in priority order, even when it belongs to several groups.
class OrderedMoves {
public:
    // Start with the hint groups when a policy is available so inference can be deferred.
    OrderedMoves(const MoveGroups& groups, Bitboard legal, bool use_policy)
        : classical_(groups), pending_(use_policy ? classical_.subspan(pv_group) : classical_),
          remaining_(legal) {}

    // Return the mask of legal moves the iterator has yet to yield.
    Bitboard remaining() const {
        return remaining_;
    }

    // Yield each legal move once, taking higher-priority groups first.
    template <class RankByPolicy>
    std::optional<Move> next(RankByPolicy rank_by_policy) {
        // Every legal move has already been yielded, including moves shared by several groups.
        if (!remaining_) {
            return std::nullopt;
        }
        while (!current_group_) {
            if (pending_.empty()) {
                // Both hints were tried. Only now pay for a policy prediction.
                pending_ = rank_by_policy(remaining_);
                if (pending_.empty()) {
                    pending_ = classical_.first(pv_group);
                }
            }
            // Skip holes already tried in a higher-priority group.
            current_group_ = pending_.back() & remaining_;
            pending_ = pending_.first(pending_.size() - 1);
        }
        const auto hole = static_cast<std::uint8_t>(pop_lowest_hole(current_group_));
        remaining_ &= ~(Bitboard{1} << hole);
        return Move{hole};
    }

private:
    std::span<const Bitboard> classical_;
    std::span<const Bitboard> pending_;
    Bitboard remaining_;
    Bitboard current_group_{};
};

} // namespace pretahovana::detail
