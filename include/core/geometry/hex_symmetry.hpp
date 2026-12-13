#pragma once

#include <core/types.hpp>

#include <array>
#include <bit>

namespace pretahovana {

// One orientation of a hex board, mapping each source hole to its destination.
template<class Geometry = CompetitionGeometry>
class HexSymmetry {
public:
    // Six rotations (identity first), then the same rotations after reflecting across q = r.
    static const std::array<HexSymmetry, 12>& all() {
        static constexpr auto table = [] {
            std::array<HexSymmetry, 12> result{};
            for (std::uint8_t hole = 0; hole < Geometry::board_size; ++hole) {
                const Axial source = Geometry::to_axial(hole).value();
                for (int mirror = 0; mirror < 2; ++mirror) {
                    Axial cell = mirror ? Axial{source.r, source.q} : source;
                    for (int turn = 0; turn < 6; ++turn) {
                        auto& symmetry = result[6 * mirror + turn];
                        const auto destination = static_cast<std::uint8_t>(Geometry::to_hole(cell).value());
                        symmetry.destinations_[hole] = destination;
                        symmetry.sources_[destination] = hole;
                        cell = {-cell.r, cell.q + cell.r}; // Rotate by one sixth of a turn.
                    }
                }
            }
            return result;
        }();
        return table;
    }

    // Map a move into this orientation, retaining the board's row-order indexing.
    constexpr Move transform(Move move) const {
        return Move{destinations_.at(move.hole)};
    }

    // Recover the source hole for a move expressed in this orientation.
    constexpr Move inverse_transform(Move move) const {
        return Move{sources_.at(move.hole)};
    }

    // Map an occupancy, legal-move or other board mask using the same hole permutation.
    constexpr Bitboard transform(Bitboard mask) const {
        Bitboard mapped = 0;
        while (mask) {
            const auto hole = std::countr_zero(mask);
            mapped |= Bitboard{1} << destinations_.at(hole);
            mask &= mask - 1;
        }
        return mapped;
    }

private:
    constexpr HexSymmetry() = default;
    std::array<std::uint8_t, Geometry::board_size> destinations_{};
    std::array<std::uint8_t, Geometry::board_size> sources_{};
};

} // namespace pretahovana
