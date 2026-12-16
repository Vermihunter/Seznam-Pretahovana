#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include <fstream>
#include <replay/game_history.hpp>
#include <sstream>
#include <stdexcept>

namespace {
using namespace pretahovana;
using nlohmann::json;

json fixture() {
    std::ifstream input(REPLAY_FIXTURES_DIR "/training.json");
    return json::parse(input);
}

replay::GameHistory load(const json& game) {
    std::istringstream input(game.dump());
    return replay::load_history(input);
}

void expect_error(const json& game, const std::string& field) {
    try {
        load(game);
        FAIL() << "Accepted invalid history";
    } catch (const std::invalid_argument& error) {
        EXPECT_NE(std::string(error.what()).find(field), std::string::npos) << error.what();
    }
}

TEST(ReplayHistory, LoadsConfirmedTrainingMovesInOrder) {
    const auto history = load(fixture());
    EXPECT_EQ(history.you_are, protocol::Side::first);
    EXPECT_EQ(history.opening[0].hole, 14);
    EXPECT_EQ(history.opening[3].hole, 13);
    ASSERT_EQ(history.moves.size(), 33u);
    EXPECT_EQ(history.moves[0].by, protocol::MoveAuthor::you);
    EXPECT_EQ(history.moves[0].hole, 12);
    EXPECT_EQ(history.moves[1].by, protocol::MoveAuthor::owl);
    EXPECT_EQ(history.moves[1].hole, 24);
    EXPECT_EQ(history.moves[2].flipped, std::vector<int>{13});
}

TEST(ReplayHistory, AcceptsHistoryThroughCurrentPlyAsSecond) {
    auto moves = fixture().at("moves");
    moves.erase(moves.begin() + 4, moves.end());
    moves.push_back({{"by", "owl"}, {"stone", "o"}, {"hole", 12}, {"flipped", json::array()}});
    const auto history = load({{"moves", moves}, {"ply", 5}, {"you_are", "second"}});
    ASSERT_EQ(history.moves.size(), 1u);
    EXPECT_EQ(history.moves.front().stone, protocol::Stone::o);
}

TEST(ReplayHistory, RejectsUnconfirmedOrMissingHistory) {
    expect_error({{"event", "move_chosen"}, {"hole", 12}}, "moves");
    auto game = fixture();
    game.erase("moves");
    expect_error(game, "moves");
}

TEST(ReplayHistory, RejectsTruncatedHistory) {
    auto game = fixture();
    game["moves"].erase(36);
    expect_error(game, "ply");
    game["moves"] = json::array({1, 2, 3});
    game["ply"] = 3;
    expect_error(game, "moves");
}

TEST(ReplayHistory, IdentifiesMalformedEntries) {
    auto game = fixture();
    game["moves"][6]["flipped"] = {37};
    expect_error(game, "moves[6]");
    game["moves"][5].erase("hole");
    expect_error(game, "moves[5]");
    game["moves"][4]["by"] = "owl";
    expect_error(game, "moves[4]");
    game["moves"][3]["stone"] = "x";
    expect_error(game, "moves[3]");
    game["moves"][1]["hole"] = 14;
    expect_error(game, "moves[1]");
}

TEST(ReplayHistory, ReportsInvalidJson) {
    std::istringstream input("{");
    EXPECT_THROW(replay::load_history(input), std::invalid_argument);
}
}
