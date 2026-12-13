#include <players/player.hpp>

#include <gtest/gtest.h>

#include <bit>

namespace pretahovana {
namespace {

class TestPlayer final : public IPlayer<> {
public:
    SearchResult choose_move(const Board<>& board, Side side, SearchLimits limits) override {
        EXPECT_EQ(side, Side::second);
        EXPECT_EQ(limits.deadline, expected_deadline);
        const Bitboard legal = board.legal_moves();
        if (legal == 0) {
            return {};
        }
        const Move first_legal{static_cast<std::uint8_t>(std::countr_zero(legal))};
        return {first_legal, 1, std::chrono::milliseconds{2}};
    }

    std::chrono::steady_clock::time_point expected_deadline;
};

TEST(PlayerInterfaceTest, PassesPositionSideAndDeadlineAndReturnsSearchMetrics) {
    const auto board = Board<>::from_stones(1, 0).value();
    TestPlayer player;
    player.expected_deadline = std::chrono::steady_clock::now() + std::chrono::seconds{1};
    IPlayer<>& strategy = player;
    const auto result = strategy.choose_move(board, Side::second, {player.expected_deadline});

    EXPECT_EQ(result.move, Move{1});
    EXPECT_EQ(result.nodes_visited, 1u);
    EXPECT_EQ(result.elapsed, std::chrono::milliseconds{2});
    EXPECT_EQ(board.occupancy(), 1u);
}

TEST(PlayerInterfaceTest, RepresentsNoMoveOnFullBoard) {
    const auto full = Board<>::from_stones(valid_cell_mask, 0).value();
    TestPlayer player;
    player.expected_deadline = std::chrono::steady_clock::time_point::max();
    EXPECT_FALSE(player.choose_move(full, Side::second, {}).move);
}

} // namespace
} // namespace pretahovana
