#include <core/greedy_player.hpp>
#include <core/local_game.hpp>
#include <core/opening.hpp>
#include <gtest/gtest.h>

namespace pretahovana {
namespace {

class FixedPlayer final : public IPlayer<> {
public:
    explicit FixedPlayer(std::optional<Move> move) : move_(move) {}

    SearchResult choose_move(const Board<>&, Side side, SearchLimits) override {
        ++calls;
        last_side = side;
        return {move_};
    }

    int calls{};
    std::optional<Side> last_side;

private:
    std::optional<Move> move_;
};

TEST(LocalGameTest, RunsRandomAgainstGreedyFromAnOpening) {
    RandomPlayer<> first(17);
    GreedyPlayer<> second;
    const auto result = run_game(first, second, generate_opening(42).board);
    EXPECT_FALSE(result.illegal_move_by);
    EXPECT_TRUE(result.board.is_terminal());
    EXPECT_EQ(result.board.stone_count(Side::first) + result.board.stone_count(Side::second), 37);
}

TEST(LocalGameTest, StartsWithSpecifiedSideAndKeepsAbsoluteScores) {
    const auto start = Board<>::from_stones(valid_cell_mask ^ 3, 0).value();
    FixedPlayer first(Move{1}), second(Move{0});
    const auto result = run_game(first, second, start, Side::second);
    ASSERT_FALSE(result.illegal_move_by);
    EXPECT_EQ(first.calls, 1);
    EXPECT_EQ(second.calls, 1);
    EXPECT_EQ(first.last_side, Side::first);
    EXPECT_EQ(second.last_side, Side::second);
    // First fills hole 1 and captures second's corner stone at hole 0.
    EXPECT_EQ(result.board.score(Side::first), 37);
    EXPECT_EQ(result.board.score(Side::second), -37);
}

TEST(LocalGameTest, RejectsOccupiedOutOfRangeAndMissingMoves) {
    const auto start = Board<>::from_stones(1, 0).value();
    for (auto move : {std::optional<Move>{Move{0}}, std::optional<Move>{Move{255}}, std::optional<Move>{}}) {
        FixedPlayer first(Move{1}), second(move);
        const auto result = run_game(first, second, start, Side::second);
        EXPECT_EQ(result.illegal_move_by, Side::second);
        EXPECT_EQ(first.calls, 0);
        EXPECT_EQ(result.board.first_stones(), 1u);
        EXPECT_EQ(result.board.second_stones(), 0u);
    }
}

} // namespace
} // namespace pretahovana
