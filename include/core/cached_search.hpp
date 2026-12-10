#pragma once

#include <core/negamax.hpp>
#include <core/transposition_table.hpp>
#include <vector>

namespace pretahovana::detail {

// Classify a completed score against the window supplied on entry.
inline ScoreBound classify_score(int score, std::int64_t alpha, std::int64_t beta) {
    if (score <= alpha) return ScoreBound::upper;
    if (score >= beta) return ScoreBound::lower;
    return ScoreBound::exact;
}

template<class Geometry>
std::optional<NegamaxResult> cached_reply(const TranspositionTable& table, const PositionKey& key,
                                         const Board<Geometry>& board, Side side, int depth,
                                         std::int64_t alpha, std::int64_t beta, std::vector<Move>& line) {
    auto hit = table.lookup(key);
    // Different fixed horizons may return different values for the same board.
    if (!hit || hit->depth != depth) return std::nullopt;
    const NegamaxResult result{hit->score, hit->best_move};
    if (hit->bound != ScoreBound::upper && hit->score >= beta) return result;
    if (hit->bound != ScoreBound::lower && hit->score <= alpha) return result;
    if (hit->bound != ScoreBound::exact) return std::nullopt;

    // An in-window hit must supply the entire PV. If a collision evicted any
    // link, search this node normally so the completed iteration has a full line.
    auto position = board;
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
