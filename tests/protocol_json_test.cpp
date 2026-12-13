#include <protocol/json.hpp>

#include <gtest/gtest.h>

#include <fstream>

namespace pretahovana::protocol {
namespace {
using Json = nlohmann::json;

Json fixture(const std::string& name) {
    std::ifstream input(std::string(PROTOCOL_FIXTURES_DIR) + "/" + name + ".json");
    return Json::parse(input);
}

TEST(ProtocolJsonTest, MoveRequestUsesStrictBoundedIntegers) {
    const Json payload = {{"hole", 18}, {"ply", 4}};
    EXPECT_EQ(Json(payload.get<MoveRequest>()), payload);
    for (const Json& hole : std::vector<Json>{-1, 37, 18.5, true, "18", UINT64_MAX}) {
        auto invalid = payload;
        invalid["hole"] = hole;
        EXPECT_THROW(invalid.get<MoveRequest>(), std::exception);
    }
    EXPECT_THROW(Json({{"hole", 0}}).get<MoveRequest>(), std::exception);
    EXPECT_EQ(Json({{"level", 5}}).get<CreateGameRequest>().side, RequestedSide::random);
}

TEST(ProtocolJsonTest, MatchesOfficialPayloads) {
    auto game = fixture("game");
    EXPECT_EQ(Json(game.get<Game>()), game);
    auto match = fixture("match");
    auto invalid_match = match;
    invalid_match["first"]["avg_stones"] = true;
    EXPECT_THROW(invalid_match.get<Match>(), std::exception);
    EXPECT_EQ(Json(match.get<Match>()), match);
    auto next = fixture("next");
    EXPECT_EQ(Json(next.get<Next>()), next);
    const Json error = {{"error", "wrong_ply"}, {"message", "Stale move"}, {"game", game}};
    EXPECT_EQ(Json(error.get<Error>()), error);
}

TEST(ProtocolJsonTest, FinishedGamesCanOmitTheMoveLimit) {
    auto game = fixture("game");
    game.erase("move_limit_ms");
    EXPECT_THROW(game.get<Game>(), std::exception); // Still playing.

    game["to_move"] = nullptr;
    game["legal_moves"] = Json::array();
    game.erase("deadline");
    for (const char* status : {"won", "lost", "lost_on_time"}) {
        game["status"] = status;
        EXPECT_EQ(Json(game.get<Game>()), game);
    }
    game["move_limit_ms"] = -1;
    EXPECT_THROW(game.get<Game>(), std::exception);
}

TEST(ProtocolJsonTest, DistinguishesRequiredNullFromOmittedFields) {
    auto game = fixture("game");
    game["status"] = "lost_on_time";
    game["to_move"] = nullptr;
    game["legal_moves"] = Json::array();
    game.erase("deadline");
    EXPECT_EQ(Json(game.get<Game>()), game);
    game["deadline"] = nullptr;
    EXPECT_THROW(game.get<Game>(), std::exception);
    game.erase("deadline");
    game.erase("to_move");
    EXPECT_THROW(game.get<Game>(), std::exception);
    game = fixture("game");
    game["status"] = "paused";
    EXPECT_THROW(game.get<Game>(), std::exception);
    game = fixture("game");
    game["last_moves"][0]["flipped"] = {1.5};
    EXPECT_THROW(game.get<Game>(), std::exception);
}
} // namespace
} // namespace pretahovana::protocol
