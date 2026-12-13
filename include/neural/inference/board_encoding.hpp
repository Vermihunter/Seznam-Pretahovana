#pragma once

#include <search/alphabeta/position_key.hpp>
#include <search/mcts/mcts_position.hpp>

#include <ATen/ops/empty.h>

#include <iterator>
#include <span>

namespace pretahovana::neural {

// Fill one feature row from already-relative bitboards.
template <class Geometry>
void encode_stone_planes(at::TensorAccessor<float, 1> row, Bitboard own, Bitboard opponent) {
    constexpr int holes = Geometry::board_size;
    for (int hole = 0; hole < holes; ++hole) {
        const Bitboard bit = Bitboard{1} << hole;
        row[hole] = (own & bit) != 0;
        row[holes + hole] = (opponent & bit) != 0;
    }
}

// Encode one CPU float32 row per position: own stones, then opponent stones, in hole order.
template <class Geometry>
at::Tensor encode_boards(std::span<const MctsPosition<Geometry>> positions) {
    constexpr int holes = Geometry::board_size;
    const auto options = at::TensorOptions().device(at::kCPU).dtype(at::kFloat);
    at::Tensor features = at::empty({std::ssize(positions), 2 * holes}, options);
    auto rows = features.accessor<float, 2>();
    for (std::size_t i = 0; i < positions.size(); ++i) {
        const auto& position = positions[i];
        const auto stones = PositionKey::from(position.board, position.to_move);
        encode_stone_planes<Geometry>(rows[i], stones.own, stones.opponent);
    }
    return features;
}

// Encode a single position as a flat vector of twice the geometry's hole count.
template <class Geometry>
at::Tensor encode_board(const MctsPosition<Geometry>& position) {
    return encode_boards<Geometry>({&position, 1}).squeeze(0);
}

} // namespace pretahovana::neural
