#include <http/client/response.hpp>

#include <gtest/gtest.h>

#include <fstream>
#include <string>

namespace {
using namespace pretahovana;
using http::Response;

nlohmann::json game_fixture() {
    std::ifstream input(std::string(PROTOCOL_FIXTURES_DIR) + "/game.json");
    return nlohmann::json::parse(input);
}

TEST(HttpResponseTest, DecodesSuccessfulMoveResponse) {
    const auto game = game_fixture();
    const Response response{200, game.dump()};
    EXPECT_EQ(response.decode<protocol::Game>().id, game.at("id").get<std::string>());
}

TEST(HttpResponseTest, PreservesStatusAndOfficialRecoveryState) {
    const auto game = game_fixture();
    const nlohmann::json body = {{"error", "illegal_move"},
                                 {"message", "Hole occupied"},
                                 {"game", game},
                                 {"legal_moves", {1, 2}}};
    const Response response{409, body.dump()};
    try {
        response.decode<protocol::Game>();
        FAIL() << "A rejected move was accepted";
    } catch (const http::HttpError& error) {
        EXPECT_EQ(error.status, 409);
        ASSERT_TRUE(error.details);
        EXPECT_EQ(error.details->error, "illegal_move");
        EXPECT_EQ(error.details->message, "Hole occupied");
        ASSERT_TRUE(error.details->game);
        EXPECT_EQ(error.details->game->ply, game.at("ply").get<int>());
        ASSERT_TRUE(error.details->legal_moves);
        EXPECT_EQ(*error.details->legal_moves, (std::vector<int>{1, 2}));
    }
}

TEST(HttpResponseTest, PreservesGatewayStatusWithoutAnApiErrorBody) {
    for (const char* body : {"<html>Bad gateway</html>", "{", "{}", ""}) {
        const Response response{502, body};
        try {
            response.decode<protocol::Game>();
            FAIL() << "A gateway error was accepted";
        } catch (const http::HttpError& error) {
            EXPECT_EQ(error.status, 502);
            EXPECT_FALSE(error.details);
        }
    }
}

TEST(HttpResponseTest, RejectsInvalidSuccessfulMoveResponses) {
    auto game = game_fixture();
    game["ply"] = -1;
    for (const std::string& body : {std::string("{"), std::string("{}"), game.dump()}) {
        const Response response{200, body};
        try {
            response.decode<protocol::Game>();
            FAIL() << "An invalid move response was accepted";
        } catch (const http::ProtocolError& error) {
            EXPECT_EQ(error.status, 200);
        }
    }
}
} // namespace
