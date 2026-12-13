#pragma once

#include <core/random_move.hpp>
#include <players/player.hpp>

#include <random>

namespace pretahovana {

template <class Geometry = CompetitionGeometry>
class RandomPlayer final : public IPlayer<Geometry> {
public:
    explicit RandomPlayer(std::uint32_t seed) : rng_(seed) {}

    // Select a vacant hole without searching successor positions.
    SearchResult choose_move(const Board<Geometry>& board, Side, SearchLimits) override {
        const auto start = std::chrono::steady_clock::now();
        SearchResult result;
        result.move = random_move(board.legal_moves(), rng_);
        result.elapsed = std::chrono::steady_clock::now() - start;
        return result;
    }

private:
    std::mt19937 rng_;
};

} // namespace pretahovana
