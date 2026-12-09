#include <core/tournament.hpp>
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

} // namespace
} // namespace pretahovana
