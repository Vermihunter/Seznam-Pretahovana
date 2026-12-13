#include <players/classical/random_player.hpp>
#include <tournament/reporting/tournament_export.hpp>
#include <tournament/tournament.hpp>

#include <gtest/gtest.h>

namespace pretahovana {
namespace {
TEST(TournamentExportTest, ParsedGamesReproduceScoresAcrossSwappedSeats) {
    RandomPlayer<> a(17), b(29);
    auto games = run_paired_tournament(a, b, 4, 42);
    games[1].timed_out_by = Side::second;
    TournamentConfig config{
        42, {"Random A", 17}, {"Random B", 29}, std::chrono::milliseconds(30), 1};
    const auto doc = nlohmann::json::parse(export_tournament(config, games));
    EXPECT_EQ(doc.at("config").at("a").at("seed"), 17);
    EXPECT_EQ(doc.at("config").at("b").at("type"), "Random B");
    EXPECT_EQ(doc.at("config").at("move_budget_ns"), 30000000);
    ASSERT_EQ(doc.at("games").size(), 4u);
    int stones_a = 0, stones_b = 0;
    for (std::size_t i = 0; i < games.size(); ++i) {
        const auto& game = doc.at("games").at(i);
        EXPECT_EQ(game.at("opening_seed"), 42 + i / 2);
        EXPECT_EQ(game.at("first_player"), i % 2 ? "b" : "a");
        EXPECT_EQ(game.at("moves").size(), games[i].history.size());
        const auto first = game.at("stones").at("first").get<int>();
        const auto second = game.at("stones").at("second").get<int>();
        stones_a += i % 2 ? second : first;
        stones_b += i % 2 ? first : second;
    }
    EXPECT_EQ(doc.at("games").at(1).at("stones").at("second"), 0);
    EXPECT_EQ(doc.at("statistics").at("a").at("as_second").at("timeouts"), 1);
    EXPECT_EQ(doc.at("statistics").at("a").at("total").at("stones"), stones_a);
    EXPECT_EQ(doc.at("statistics").at("b").at("total").at("stones"), stones_b);
}
} // namespace
} // namespace pretahovana
