#pragma once

#include <search/alphabeta/classical_move_order.hpp>
#include <search/alphabeta/negamax.hpp>
#include <search/alphabeta/transposition_table.hpp>

#include <vector>

namespace pretahovana::detail {

// Classify a completed score against the window supplied on entry.
inline ScoreBound classify_score(int score, std::int64_t alpha, std::int64_t beta) {
    if (score <= alpha) {
        return ScoreBound::upper;
    }
    if (score >= beta) {
        return ScoreBound::lower;
    }
    return ScoreBound::exact;
}

// Rebuild the full continuation from exact cache entries, discarding a partial line.
template <class Geometry, class Table>
bool restore_exact_line(const Table& table, const TranspositionEntry& entry,
                        Board<Geometry> position, Side side, int depth, std::vector<Move>& line) {
    std::optional<TranspositionEntry> hit = entry;
    for (int remaining = depth; remaining > 0; --remaining) {
        if (!hit || hit->bound != ScoreBound::exact || hit->depth != remaining || !hit->best_move) {
            break;
        }
        const auto next = position.play(side, *hit->best_move);
        if (!next) {
            break;
        }
        line.push_back(*hit->best_move);
        // The line now reaches the requested depth.
        if (remaining == 1) {
            return true;
        }
        side = *next;
        hit = table.lookup(PositionKey::from(position, side));
    }
    // Discard the partial line if any entry was missing or unusable.
    line.clear();
    return false;
}

// A legal cached move guides ordering at any depth. Only a matching horizon can supply a score.
template <class Geometry, class Table>
std::optional<NegamaxResult> probe_cache(const Table* table, const PositionKey& key,
                                         const Board<Geometry>& board, Side side, int depth,
                                         Bitboard legal, std::int64_t alpha, std::int64_t beta,
                                         Bitboard& table_move, std::vector<Move>& line) {
    if (!table) {
        return std::nullopt;
    }
    const auto entry = table->lookup(key);
    if (!entry || !entry->best_move) {
        return std::nullopt;
    }
    table_move = legal_move_bit(*entry->best_move, legal);
    // A legal move from another depth can still guide ordering.
    if (!table_move || entry->depth != depth) {
        return std::nullopt;
    }
    // Use a bound only when it settles the caller's window.
    const NegamaxResult result{entry->score, entry->best_move};
    switch (entry->bound) {
    case ScoreBound::lower:
        if (entry->score >= beta) {
            return result;
        }
        break;
    case ScoreBound::upper:
        if (entry->score <= alpha) {
            return result;
        }
        break;
    case ScoreBound::exact:
        // Outside the window, the score alone settles this node.
        if (entry->score <= alpha || entry->score >= beta) {
            return result;
        }
        // An in-window hit must supply the entire line. A collision may have evicted a child.
        if (restore_exact_line(*table, *entry, board, side, depth, line)) {
            return result;
        }
        break;
    }
    return std::nullopt;
}

} // namespace pretahovana::detail
