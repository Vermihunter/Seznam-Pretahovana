#include <protocol/json/game.hpp>
#include <protocol/position.hpp>

#include <gtest/gtest.h>

#include <fstream>

namespace {
using namespace pretahovana;

protocol::Game opening(protocol::Side side = protocol::Side::first) {
    protocol::Game game{};
    game.you_are = side;
    game.status = protocol::GameStatus::playing;
    game.to_move = protocol::ToMove::you;
    game.board = side == protocol::Side::first ? "xoxo" : "oxoxo";
    game.ply = static_cast<int>(game.board.size());
    game.board.resize(board_size, '.');
    for (int hole = board_size - 1; hole >= game.ply; --hole)
        game.legal_moves.push_back(hole);
    return game;
}

TEST(ProtocolPositionTest, MapsBothOpeningPerspectivesToAbsoluteSides) {
    for (auto side : {protocol::Side::first, protocol::Side::second}) {
        const auto game = opening(side);
        const auto position = protocol::to_position(game);
        const bool first = side == protocol::Side::first;
        EXPECT_EQ(position.client_side, first ? Side::first : Side::second);
        EXPECT_EQ(position.to_move, position.client_side);
        EXPECT_EQ(position.ply, first ? 4 : 5);
        EXPECT_EQ(position.board.first_stones(), first ? 0b00101u : 0b10101u);
        EXPECT_EQ(position.board.second_stones(), 0b01010u);
    }
}

TEST(ProtocolPositionTest, ConvertsThePublishedMidgameSnapshot) {
    std::ifstream input(std::string(PROTOCOL_FIXTURES_DIR) + "/game.json");
    ASSERT_TRUE(input);
    const auto game = nlohmann::json::parse(input).get<protocol::Game>();
    const auto position = protocol::to_position(game);
    EXPECT_EQ(position.ply, 8);
    EXPECT_EQ(position.to_move, Side::first);
    EXPECT_EQ(position.board.stone_count(Side::first), game.stones.you);
    EXPECT_EQ(position.board.stone_count(Side::second), game.stones.owl);
}

TEST(ProtocolPositionTest, FinishedAndTimedOutGamesHaveNoTurn) {
    auto game = opening(protocol::Side::second);
    game.status = protocol::GameStatus::lost_on_time;
    game.to_move.reset();
    game.legal_moves.clear();
    auto timeout = protocol::to_position(game);
    EXPECT_FALSE(timeout.to_move);
    EXPECT_FALSE(timeout.board.is_terminal());
    EXPECT_EQ(timeout.ply, 5);

    for (auto status : {protocol::GameStatus::won, protocol::GameStatus::lost}) {
        game.status = status;
        game.board.assign(board_size, status == protocol::GameStatus::won ? 'x' : 'o');
        game.ply = board_size;
        const auto terminal = protocol::to_position(game);
        EXPECT_FALSE(terminal.to_move);
        EXPECT_EQ(terminal.client_side, Side::second);
        EXPECT_TRUE(terminal.board.is_terminal());
        EXPECT_EQ(terminal.ply, board_size);
    }
}

TEST(ProtocolPositionTest, RejectsInvalidBoardPlyOrTurn) {
    auto game = opening();
    game.board.pop_back();
    EXPECT_THROW(protocol::to_position(game), std::invalid_argument);
    game.board.push_back('?');
    EXPECT_THROW(protocol::to_position(game), std::invalid_argument);
    game = opening();
    ++game.ply;
    EXPECT_THROW(protocol::to_position(game), std::invalid_argument);
    game = opening();
    game.to_move.reset();
    EXPECT_THROW(protocol::to_position(game), std::invalid_argument);
    game = opening();
    game.you_are = protocol::Side::second;
    EXPECT_THROW(protocol::to_position(game), std::invalid_argument);
}

TEST(ProtocolPositionTest, RejectsInvalidLegalMoves) {
    for (int replacement : {-1, board_size, 0, board_size - 2}) {
        auto game = opening();
        game.legal_moves.front() = replacement;
        EXPECT_THROW(protocol::to_position(game), std::invalid_argument);
    }
    auto game = opening();
    game.legal_moves.pop_back();
    EXPECT_THROW(protocol::to_position(game), std::invalid_argument);
    game.status = protocol::GameStatus::lost_on_time;
    game.to_move.reset();
    EXPECT_THROW(protocol::to_position(game), std::invalid_argument);
}
} // namespace
