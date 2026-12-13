#include <http/competition/match_checkpoint.hpp>
#include <players/classical/greedy_player.hpp>

#include <gtest/gtest.h>

#include <cstdlib>
#include <fstream>

namespace {
using namespace pretahovana;
namespace fs = std::filesystem;

TEST(MatchCheckpointTest, RestartsWithActiveGamesWithoutCreatingAnotherMatch) {
    const char* url = std::getenv("TEST_MOCK_URL");
    const char* directory = std::getenv("TEST_CHECKPOINT_DIR");
    ASSERT_NE(url, nullptr);
    ASSERT_NE(directory, nullptr);
    const auto path = fs::path(directory) / "competition.json";
    http::ClientConfig config{.base_url = url, .token = "integration-token", .concurrency = 2};
    const auto player = [] { return std::make_unique<GreedyPlayer<>>(); };
    std::string match_id;
    std::string first_id;
    std::string second_id;

    http::Client observer(config);
    const auto before = observer.me().matches;
    EXPECT_THROW(http::resume_saved_match(config, path, player), std::runtime_error);
    {
        http::Client original(config);
        match_id = http::create_saved_match(original, path).id;
        std::ifstream input(path);
        ASSERT_TRUE(input);
        EXPECT_EQ(nlohmann::json::parse(input), (nlohmann::json{{"match_id", match_id}}));
        EXPECT_THROW(http::create_saved_match(original, path), std::runtime_error);

        auto first = original.next_game(match_id).game;
        auto second = original.next_game(match_id).game;
        ASSERT_TRUE(first);
        ASSERT_TRUE(second);
        first_id = first->id;
        second_id = second->id;
        ASSERT_FALSE(first->legal_moves.empty());
        original.submit_move(first_id, first->legal_moves.front(), first->ply);
    }

    auto result = http::resume_saved_match(config, path, player);
    EXPECT_EQ(result.match.id, match_id);
    EXPECT_EQ(result.match.games.finished, 100);
    EXPECT_EQ(result.unissued_games(), 0);
    EXPECT_EQ(observer.game(first_id).ply, board_size);
    EXPECT_EQ(observer.game(second_id).ply, board_size);

    const auto finished = http::resume_saved_match(config, path, {});
    EXPECT_EQ(finished.match.stones, result.match.stones);
    EXPECT_EQ(observer.me().matches, before + 1);
}
} // namespace
