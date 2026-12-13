#pragma once

#include <search/alphabeta/negamax.hpp>
#include <search/alphabeta/transposition_table.hpp>
#include <vector>

namespace pretahovana::detail {

// Classify a completed score against the window supplied on entry.
inline ScoreBound classify_score(int score, std::int64_t alpha, std::int64_t beta) {
    if (score <= alpha) return ScoreBound::upper;
    if (score >= beta) return ScoreBound::lower;
    return ScoreBound::exact;
}

template<class Geometry, class Table>
std::optional<NegamaxResult> cached_reply(const Table& table, const TranspositionEntry& entry,
                                         const Board<Geometry>& board, Side side, int depth,
                                         std::int64_t alpha, std::int64_t beta, std::vector<Move>& line) {
    const NegamaxResult result{entry.score, entry.best_move};
    if (entry.bound != ScoreBound::upper && entry.score >= beta) return result;
    if (entry.bound != ScoreBound::lower && entry.score <= alpha) return result;
    if (entry.bound != ScoreBound::exact) return std::nullopt;

    // An in-window hit must supply the entire PV. If a collision evicted any
    // link, search this node normally so the completed iteration has a full line.
    auto position = board;
    std::optional<TranspositionEntry> hit = entry;
    for (int remaining = depth; remaining > 0; --remaining) {
        if (!hit || hit->bound != ScoreBound::exact || hit->depth != remaining || !hit->best_move) break;
        const auto next = position.play(side, *hit->best_move);
        if (!next) break;
        line.push_back(*hit->best_move);
        if (remaining == 1) return result;
        side = *next;
        hit = table.lookup(PositionKey::from(position, side));
    }
    line.clear();
    return std::nullopt;
}

} // namespace pretahovana::detail
