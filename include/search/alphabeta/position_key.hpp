#pragma once

#include <core/board/board.hpp>

namespace pretahovana {

// Exact position identity from the side-to-move's perspective.
struct PositionKey {
    Bitboard own;
    Bitboard opponent;
    int hole_count; // Each supported hex radius has a distinct hole count.

    template <class Geometry>
    static constexpr PositionKey from(const Board<Geometry>& board, Side to_move) {
        if (to_move == Side::first) {
            return {board.first_stones(), board.second_stones(), Geometry::board_size};
        }
        return {board.second_stones(), board.first_stones(), Geometry::board_size};
    }

    bool operator==(const PositionKey&) const = default;

    // Use the hash to select a table slot. Compare the full key on lookup:
    // different positions can produce the same 64-bit hash.
    constexpr std::uint64_t hash() const {
        const std::uint64_t geometry_salt = std::uint64_t(hole_count) * 0x9e3779b97f4a7c15ULL;
        return mix(own ^ mix(opponent ^ geometry_salt));
    }

private:
    // SplitMix64's finalizer spreads changes in either bitboard across the hash.
    static constexpr std::uint64_t mix(std::uint64_t value) {
        value = (value ^ (value >> 30)) * 0xbf58476d1ce4e5b9ULL;
        value = (value ^ (value >> 27)) * 0x94d049bb133111ebULL;
        return value ^ (value >> 31);
    }
};

} // namespace pretahovana
