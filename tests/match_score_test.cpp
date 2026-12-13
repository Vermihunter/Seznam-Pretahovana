#include <mock_server/sessions/match_issuance.hpp>
#include <mock_server/sessions/match_score.hpp>
#include <protocol/json/match.hpp>

#include <gtest/gtest.h>

#include <fstream>

namespace pretahovana::mock_server {
namespace {

TEST(MatchScoreTest, ReproducesCompetitionFixtureFromStoredPositions) {
    std::ifstream input(std::string(PROTOCOL_FIXTURES_DIR) + "/match.json");
    const auto fixture = nlohmann::json::parse(input);
    MatchSession match;
    GameSessionStore games;
    auto expected_games = fixture.at("list").get<std::vector<protocol::MatchGame>>();
    for (auto& entry : expected_games) {
        GameSession game;
        game.status = entry.status;
        const bool first = entry.you_are == protocol::Side::first;
        game.you_are = first ? Side::first : Side::second;

        // A timeout forfeits the client's stones even on a nonempty board.
        const int stones =
            entry.status == protocol::GameStatus::lost_on_time ? 8 : entry.stones.value_or(1);
        const Bitboard client = (Bitboard{1} << stones) - 1;
        const Bitboard owl = valid_cell_mask ^ client;
        game.board = Board<>::from_stones(first ? client : owl, first ? owl : client).value();
        auto& pair = match.pairs.at(entry.pair);
        auto& slot = first ? pair.as_first : pair.as_second;
        entry.game = games.create_match_game(game).value();
        slot = entry.game;
    }

    for (int poll = 0; poll < 2; ++poll) {
        const auto records = refresh_match_score(match, games, std::chrono::steady_clock::now());
        EXPECT_EQ(nlohmann::json(records), nlohmann::json(expected_games));
        const nlohmann::json score = match_state("cup", match);
        for (const auto* field : {"games", "first", "second", "stones"}) {
            EXPECT_EQ(score.at(field), fixture.at(field)) << field;
        }
    }
}

TEST(MatchScoreTest, UnissuedGamesAfterClosingContributeZero) {
    GameSessionStore games;
    MatchSession match;
    match.closes_at = MatchSession::Clock::now() - std::chrono::minutes(1);
    GameSession won;
    won.status = protocol::GameStatus::won;
    won.board = Board<>::from_stones(valid_cell_mask, 0).value();
    match.pairs[0].as_first = games.create_match_game(won).value();

    refresh_match_score(match, games, std::chrono::steady_clock::now());
    EXPECT_EQ(match.games.issued, 1);
    EXPECT_EQ(match_state("cup", match).stones, board_size);
    EXPECT_EQ(match.first.won, 1);
    EXPECT_EQ(match.second.games, 0);
    EXPECT_FALSE(match.second.avg_stones);
}

} // namespace
} // namespace pretahovana::mock_server
