#include <core/game/opening.hpp>
#include <players/classical/greedy_player.hpp>
#include <players/classical/random_player.hpp>
#include <tournament/local_game.hpp>

#include <gtest/gtest.h>

#include <thread>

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
    for (auto move :
         {std::optional<Move>{Move{0}}, std::optional<Move>{Move{255}}, std::optional<Move>{}}) {
        FixedPlayer first(Move{1}), second(move);
        const auto result = run_game(first, second, start, Side::second);
        EXPECT_EQ(result.illegal_move_by, Side::second);
        EXPECT_EQ(first.calls, 0);
        EXPECT_EQ(result.board.first_stones(), 1u);
        EXPECT_EQ(result.board.second_stones(), 0u);
    }
}

TEST(LocalGameTest, ReplaysEveryRecordedTurnFromTheOpening) {
    const auto opening = generate_opening(42);
    RandomPlayer<> first(17);
    GreedyPlayer<> second;
    const auto game = run_game(first, second, opening.board);
    ASSERT_FALSE(game.illegal_move_by);
    ASSERT_EQ(game.history.size(), board_size - opening.moves.size());
    auto replay = game.initial_board;
    ASSERT_EQ(replay.first_stones(), opening.board.first_stones());
    ASSERT_EQ(replay.second_stones(), opening.board.second_stones());
    Side side = Side::first;
    for (const auto& turn : game.history) {
        ASSERT_EQ(turn.mover, side);
        EXPECT_EQ(turn.flipped, replay.captures(side, turn.move));
        EXPECT_GE(turn.thinking_time, std::chrono::steady_clock::duration::zero());
        const auto next = replay.play(side, turn.move);
        ASSERT_TRUE(next);
        EXPECT_EQ(replay.first_stones(), turn.board_after.first_stones());
        EXPECT_EQ(replay.second_stones(), turn.board_after.second_stones());
        side = *next;
    }
    EXPECT_EQ(replay.first_stones(), game.board.first_stones());
    EXPECT_EQ(replay.second_stones(), game.board.second_stones());
}

TEST(LocalGameTest, RecordsOnlyAcceptedMovesWhenAPlayerFails) {
    FixedPlayer first(Move{0}), second(Move{0});
    const auto game = run_game(first, second, Board<>{}, Side::second);
    ASSERT_EQ(game.illegal_move_by, Side::first);
    ASSERT_EQ(game.history.size(), 1u);
    EXPECT_EQ(game.history.front().mover, Side::second);
    EXPECT_EQ(game.history.front().board_after.second_stones(), game.board.second_stones());
}

TEST(LocalGameTest, LateResponseForfeitsStonesAndPreservesPosition) {
    class SlowPlayer final : public IPlayer<> {
        SearchResult choose_move(const Board<>&, Side, SearchLimits limits) override {
            EXPECT_NE(limits.deadline, std::chrono::steady_clock::time_point::max());
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            return {Move{2}};
        }
    } slow;
    FixedPlayer first(Move{2});
    const auto start = Board<>::from_stones(1, 2).value();
    const auto game = run_game(first, slow, start, Side::second, std::chrono::milliseconds(1));
    EXPECT_EQ(game.timed_out_by, Side::second);
    EXPECT_FALSE(game.illegal_move_by);
    EXPECT_TRUE(game.history.empty());
    EXPECT_EQ(first.calls, 0);
    EXPECT_EQ(game.board.second_stones(), 2u);
    EXPECT_EQ(game.awarded_stones(Side::second), 0);
    EXPECT_EQ(game.awarded_stones(Side::first), 1);
}

} // namespace
} // namespace pretahovana
