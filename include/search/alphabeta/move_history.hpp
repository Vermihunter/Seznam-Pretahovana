#pragma once

#include <core/types.hpp>

#include <array>

namespace pretahovana::detail {

// Each mask contains the holes with a score of at least 1, 2 or 3.
// Scores start at zero for each fixed-depth search and saturate at three.
class MoveHistory {
public:
    using Levels = std::array<Bitboard, 3>;

    const Levels& levels(Side side) const {
        return sides_[index(side)].levels;
    }

    // Reward one quiet cutoff. Every 64 rewards for this side, age all of
    // its scores by one so that early cutoffs do not dominate indefinitely.
    void record(Side side, Bitboard move_bit) {
        auto& history = sides_[index(side)];
        auto& levels = history.levels;
        if (++history.rewards == 64) {
            levels = {levels[1], levels[2], 0};
            history.rewards = 0;
        }
        for (auto& level : levels) {
            if (!(level & move_bit)) {
                level |= move_bit;
                break;
            }
        }
    }

private:
    struct SideHistory {
        Levels levels{};
        unsigned rewards{};
    };
    static constexpr int index(Side side) {
        return side == Side::first ? 0 : 1;
    }
    std::array<SideHistory, 2> sides_{};
};

} // namespace pretahovana::detail
