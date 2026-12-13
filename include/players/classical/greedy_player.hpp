#pragma once

#include <players/player.hpp>

#include <bit>
#include <limits>

namespace pretahovana {

template <class Geometry = CompetitionGeometry>
class GreedyPlayer final : public IPlayer<Geometry> {
public:
    // Search one ply in hole order. Equal scores keep the lowest legal index.
    SearchResult choose_move(const Board<Geometry>& board, Side side,
                             SearchLimits limits) override {
        using Clock = std::chrono::steady_clock;
        const auto start = Clock::now();
        SearchResult result;
        int best_score = std::numeric_limits<int>::lowest();
        Bitboard remaining = board.legal_moves();
        while (remaining != 0) {
            const Move move{static_cast<std::uint8_t>(std::countr_zero(remaining))};
            if (Clock::now() >= limits.deadline) {
                if (!result.move) {
                    result.move = move;
                }
                break;
            }
            auto child = board;
            child.play_unchecked(side, move);
            const int score = child.score(side);
            ++result.nodes_visited;
            if (score > best_score) {
                best_score = score;
                result.move = move;
            }
            remaining &= remaining - 1;
        }
        result.elapsed = Clock::now() - start;
        return result;
    }
};

} // namespace pretahovana
