#include <players/classical/random_player.hpp>
#include <tournament/parallel_tournament.hpp>
#include <tournament/reporting/tournament_statistics.hpp>
#include <tournament/tournament.hpp>

#include <gtest/gtest.h>

namespace pretahovana {
namespace {

class RecordingPlayer final : public IPlayer<> {
public:
    SearchResult choose_move(const Board<>&, Side side, SearchLimits) override {
        starts.push_back(side);
        return {}; // End the game on the first turn.
    }

    std::vector<Side> starts;
};

TEST(TournamentTest, ReplaysEachOpeningWithPlayersSwapped) {
    RecordingPlayer a, b;
    const auto games = run_paired_tournament(a, b, 6, 42);
    ASSERT_EQ(games.size(), 6u);
    for (std::size_t i = 0; i < games.size(); i += 2) {
        const auto opening = generate_opening(42 + i / 2);
        for (const auto index : {i, i + 1}) {
            EXPECT_EQ(games[index].initial_board.first_stones(), opening.board.first_stones());
            EXPECT_EQ(games[index].initial_board.second_stones(), opening.board.second_stones());
        }
    }
    EXPECT_EQ(a.starts, std::vector<Side>(3, Side::first));
    EXPECT_EQ(b.starts, std::vector<Side>(3, Side::first));
}

TEST(TournamentTest, RejectsOddCountsBeforePlayAndAllowsEmptySchedule) {
    RecordingPlayer a, b;
    EXPECT_THROW(run_paired_tournament(a, b, 3, 42), std::invalid_argument);
    EXPECT_TRUE(run_paired_tournament(a, b, 0, 42).empty());
    EXPECT_TRUE(a.starts.empty());
    EXPECT_TRUE(b.starts.empty());
}

TEST(TournamentTest, SummarizesSixGamesByPlayerAndSide) {
    std::vector<GameResult<CompetitionGeometry>> games;
    for (int first_count : {12, 30, 8, 27, 5, 26}) {
        const auto first = (Bitboard{1} << first_count) - 1;
        games.push_back(
            {Board<>::from_stones(first, valid_cell_mask ^ first).value(), {}, {}, {}, {}});
    }
    const auto stats = summarize_tournament(games);
    EXPECT_EQ(stats.a.total().stones, 53u);
    EXPECT_EQ(stats.a.total().wins, 0u);
    EXPECT_EQ(stats.b.total().stones, 169u);
    EXPECT_EQ(stats.b.total().wins, 6u);
    EXPECT_EQ(stats.b.as_first.stones, 83u);
    EXPECT_EQ(stats.b.as_second.stones, 86u);
    EXPECT_EQ(stats.b.as_first.wins, 3u);
    EXPECT_EQ(stats.b.total().timeouts, 0u);
}

TEST(TournamentTest, AwardsZeroStonesForTimeoutAfterSidesSwap) {
    const auto board = Board<>::from_stones(1, 6).value();
    const std::vector<GameResult<CompetitionGeometry>> games{{board, {}, {}, {}, {}},
                                                             {board, {}, {}, {}, Side::second}};
    const auto stats = summarize_tournament(games);
    EXPECT_EQ(stats.a.as_second.stones, 0u);
    EXPECT_EQ(stats.a.as_second.timeouts, 1u);
    EXPECT_EQ(stats.a.total().timeouts, 1u);
    EXPECT_EQ(stats.b.total().timeouts, 0u);
    EXPECT_EQ(stats.b.total().wins, 2u);
    EXPECT_EQ(stats.b.total().stones, 3u);
}

TEST(TournamentTest, ParallelWorkersPreserveSeededMovesAndPairOrder) {
    auto make_a = [](std::uint32_t seed) { return RandomPlayer<>(seed + 17); };
    auto make_b = [](std::uint32_t seed) { return RandomPlayer<>(seed + 29); };
    for (auto workers : {1u, 2u, 20u}) {
        const auto games = run_parallel_tournament(make_a, make_b, 8, 42, workers);
        ASSERT_EQ(games.size(), 8u);
        for (unsigned pair = 0; pair < 4; ++pair) {
            const auto seed = 42 + pair;
            auto a = make_a(seed);
            auto b = make_b(seed);
            const auto expected = run_paired_tournament(a, b, 2, seed);
            for (unsigned seat = 0; seat < 2; ++seat) {
                const auto& actual = games[2 * pair + seat];
                ASSERT_EQ(actual.history.size(), expected[seat].history.size());
                for (std::size_t turn = 0; turn < actual.history.size(); ++turn) {
                    EXPECT_EQ(actual.history[turn].move, expected[seat].history[turn].move);
                }
                EXPECT_EQ(actual.board.first_stones(), expected[seat].board.first_stones());
                EXPECT_EQ(actual.board.second_stones(), expected[seat].board.second_stones());
            }
        }
    }
}

TEST(TournamentTest, ParallelRunnerValidatesCountsAndPropagatesPlayerErrors) {
    auto make = [](std::uint32_t seed) { return RandomPlayer<>(seed); };
    auto fail = [](std::uint32_t) -> RandomPlayer<> { throw std::runtime_error("factory failed"); };
    EXPECT_THROW(run_parallel_tournament(make, make, 2, 42, 0), std::invalid_argument);
    EXPECT_THROW(run_parallel_tournament(make, make, 3, 42, 2), std::invalid_argument);
    EXPECT_TRUE(run_parallel_tournament(make, make, 0, 42, 2).empty());
    EXPECT_THROW(run_parallel_tournament(fail, make, 4, 42, 2), std::runtime_error);
}

} // namespace
} // namespace pretahovana
