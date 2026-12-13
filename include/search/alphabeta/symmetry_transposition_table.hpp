#pragma once

#include <core/geometry/hex_symmetry.hpp>
#include <search/alphabeta/transposition_table.hpp>

#include <array>

namespace pretahovana {

// Use only when the search scores are invariant under rotations and reflections.
// Callers always see keys and moves in their own board orientation.
template <class Geometry = CompetitionGeometry>
class SymmetryTranspositionTable {
public:
    explicit SymmetryTranspositionTable(std::size_t capacity_bytes) : table_(capacity_bytes) {}

    std::optional<TranspositionEntry> lookup(const PositionKey& key) const {
        if (table_.slot_count() == 0 || key.hole_count != Geometry::board_size)
            return std::nullopt;
        const auto image = canonicalize(key);
        auto hit = table_.lookup(image.key);
        if (hit) {
            hit->key = key;
            if (hit->best_move)
                hit->best_move = image.symmetry->inverse_transform(*hit->best_move);
        }
        return hit;
    }

    void store(TranspositionEntry entry) {
        if (table_.slot_count() == 0 || entry.key.hole_count != Geometry::board_size)
            return;
        const auto image = canonicalize(entry.key);
        entry.key = image.key;
        if (entry.best_move)
            entry.best_move = image.symmetry->transform(*entry.best_move);
        table_.store(entry);
    }

private:
    using Symmetry = HexSymmetry<Geometry>;
    struct CanonicalPosition {
        PositionKey key;
        const Symmetry* symmetry;
    };

    // Each byte of an input mask contributes a precomputed set of destination bits.
    // The maps are shared by all tables of this geometry and built on first use.
    using BytePermutation = std::array<std::array<Bitboard, 256>, (Geometry::board_size + 7) / 8>;
    static const std::array<BytePermutation, 12>& mask_permutations() {
        static const auto permutations = [] {
            std::array<BytePermutation, 12> result{};
            const auto& symmetries = Symmetry::all();
            for (std::size_t i = 0; i < result.size(); ++i) {
                for (std::size_t chunk = 0; chunk < result[i].size(); ++chunk) {
                    for (Bitboard byte = 1; byte < 256; ++byte) {
                        const Bitboard mask = (byte << (8 * chunk)) & Geometry::valid_cell_mask;
                        result[i][chunk][byte] = symmetries[i].transform(mask);
                    }
                }
            }
            return result;
        }();
        return permutations;
    }

    static Bitboard transform_mask(const BytePermutation& permutation, Bitboard mask) {
        Bitboard image = 0;
        for (const auto& chunk : permutation) {
            image |= chunk[mask & 0xff];
            mask >>= 8;
        }
        return image;
    }

    static CanonicalPosition canonicalize(const PositionKey& key) {
        const auto& symmetries = Symmetry::all();
        const auto& permutations = mask_permutations();
        CanonicalPosition best{key, &symmetries.front()}; // The first orientation is the identity.
        for (std::size_t i = 1; i < symmetries.size(); ++i) {
            const Bitboard own = transform_mask(permutations[i], key.own);
            if (own > best.key.own)
                continue;
            const Bitboard opponent = transform_mask(permutations[i], key.opponent);
            if (own < best.key.own || opponent < best.key.opponent) {
                best = {{own, opponent, key.hole_count}, &symmetries[i]};
            }
        }
        return best;
    }

    TranspositionTable table_;
};

} // namespace pretahovana
