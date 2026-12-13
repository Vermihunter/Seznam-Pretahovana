#pragma once

#include <core/move_probabilities.hpp>
#include <search/alphabeta/position_key.hpp>
#include <search/mcts/mcts_reward.hpp>
#include <training/dataset/game_metadata.hpp>

#include <array>
#include <bit>
#include <cstdint>
#include <optional>
#include <stdexcept>

namespace pretahovana::training {

// One position before a move, viewed from the player who is about to act.
template <class Geometry = CompetitionGeometry>
struct TrainingSample {
    using Policy = std::array<float, Geometry::board_size>;

    std::uint64_t game_id{};
    std::uint8_t ply{}; // Placements already made, including the opening.
    Side to_move{};

    Bitboard own{};
    Bitboard opponent{};
    Policy policy{};            // Indexed by hole, in the board's original orientation.
    std::optional<float> value; // Empty until the final stone margin is known.

    std::optional<std::uint64_t>
        policy_simulations; // Completed child visits behind an MCTS target.

    // Capture a teacher or self-play decision before applying its move.
    static TrainingSample pending(const GameMetadata<Geometry>& game, const Board<Geometry>& board,
                                  Side mover, const Policy& target,
                                  std::optional<std::uint64_t> simulations = std::nullopt) {
        const auto position = PositionKey::from(board, mover);
        TrainingSample sample{.game_id = game.game_id,
                              .ply = static_cast<std::uint8_t>(std::popcount(board.occupancy())),
                              .to_move = mover,
                              .own = position.own,
                              .opponent = position.opponent,
                              .policy = target,
                              .value = std::nullopt,
                              .policy_simulations = simulations};
        sample.validate();
        return sample;
    }

    // Attach the terminal stone margin, normalized from this sample's mover's perspective.
    void finalize(const Board<Geometry>& final_board) {
        if (!final_board.is_terminal()) {
            throw std::invalid_argument("Finalizing a sample requires a full board");
        }
        validate_mover();
        value = static_cast<float>(NormalizedStoneMarginReward{}(final_board, to_move));
    }

    // Check an in-memory or decoded record, whether pending or finalized.
    void validate() const {
        const auto board = Board<Geometry>::from_stones(own, opponent);
        if (!board || board->is_terminal() || std::popcount(board->occupancy()) != ply) {
            throw std::invalid_argument("Invalid training position or ply");
        }
        validate_mover();
        if (policy_simulations == 0)
            throw std::invalid_argument("An MCTS policy target needs completed visits");
        validate_move_probabilities(*board, policy);
        if (value && !is_valid_mcts_reward(*value)) {
            throw std::invalid_argument("Training value must be finite and in [-1, 1]");
        }
    }

private:
    void validate_mover() const {
        if (to_move != Side::first && to_move != Side::second) {
            throw std::invalid_argument("Invalid training sample mover");
        }
    }
};

} // namespace pretahovana::training
