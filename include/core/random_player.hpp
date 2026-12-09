#pragma once

#include <core/player.hpp>

#include <bit>
#include <random>

namespace pretahovana {

template<class Geometry = CompetitionGeometry>
class RandomPlayer final : public IPlayer<Geometry> {
public:
    explicit RandomPlayer(std::uint32_t seed) : rng_(seed) {}

    // Select a vacant hole without searching successor positions.
    SearchResult choose_move(const Board<Geometry>& board, Side, SearchLimits) override {
        const auto start = std::chrono::steady_clock::now();
        Bitboard legal = board.legal_moves();
        SearchResult result;
        if (legal != 0) {
            std::uniform_int_distribution<int> rank(0, std::popcount(legal) - 1);
            for (int skip = rank(rng_); skip > 0; --skip) {
                legal &= legal - 1;
            }
            result.move = Move{static_cast<std::uint8_t>(std::countr_zero(legal))};
        }
        result.elapsed = std::chrono::steady_clock::now() - start;
        return result;
    }

private:
    std::mt19937 rng_;
};

} // namespace pretahovana
