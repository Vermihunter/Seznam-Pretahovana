#include <core/board/board_text.hpp>
#include <llm/prompt/board_state_prompt.hpp>

#include <gtest/gtest.h>

#include <initializer_list>

namespace pretahovana::llm {
namespace {

using nlohmann::json;

TEST(BoardStatePrompt, EmptyBoardUsesTheGeometryAndEngineHoleIndices) {
    const auto message = board_state_prompt(Board<HexGeometry<1>>{}, Side::first);
    EXPECT_EQ(message.role, Role::user);
    const json expected = {{"geometry", {{"shape", "hexagon"}, {"radius", 1}, {"holes", 7}}},
                           {"you_are", "first"},
                           {"ply", 0},
                           {"friendly", json::array()},
                           {"enemy", json::array()},
                           {"legal_moves", {0, 1, 2, 3, 4, 5, 6}}};
    EXPECT_EQ(json::parse(message.content), expected);
}

TEST(BoardStatePrompt, OpeningIsIndependentOfPlacementOrder) {
    const auto opening = [](std::initializer_list<std::uint8_t> holes) {
        Board<> board;
        Side turn = Side::first;
        for (auto hole : holes)
            turn = board.play(turn, Move{hole}).value();
        return board;
    };
    const auto a = opening({0, 30, 2, 36});
    const auto b = opening({2, 36, 0, 30});
    const auto message = board_state_prompt(a, Side::first);
    EXPECT_EQ(message.content, board_state_prompt(b, Side::first).content);
    const auto state = json::parse(message.content);
    EXPECT_EQ(state.at("friendly"), json({0, 2}));
    EXPECT_EQ(state.at("enemy"), json({30, 36}));
    EXPECT_EQ(state.at("ply"), 4);
}

TEST(BoardStatePrompt, MidgameFlipsAreReportedFromTheRequestedPerspective) {
    // At ply 18, placing on 1 flips the enemy corner at 0.
    auto board = decode_board("o...xx..........xoxoxoxoxoxoxox......", Side::first).value();
    ASSERT_EQ(std::popcount(board.occupancy()), 18);
    ASSERT_EQ(board.play(Side::first, Move{1}), Side::second);
    const auto second = json::parse(board_state_prompt(board, Side::second).content);
    const auto first = json::parse(board_state_prompt(board, Side::first).content);
    EXPECT_EQ(second.at("you_are"), "second");
    EXPECT_EQ(second.at("ply"), 19);
    EXPECT_EQ(second.at("friendly"), first.at("enemy"));
    EXPECT_EQ(second.at("enemy"), first.at("friendly"));
    EXPECT_EQ(second.at("enemy").at(0), 0);
    EXPECT_EQ(second.at("enemy").at(1), 1);
    EXPECT_EQ(second.at("legal_moves"), first.at("legal_moves"));
    EXPECT_EQ(second.at("legal_moves"),
              json({2, 3, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 31, 32, 33, 34, 35, 36}));
}

TEST(BoardStatePrompt, NearTerminalBoardKeepsTheLastLegalHole) {
    using Geometry = HexGeometry<4>;
    const Bitboard last = Bitboard{1} << 60;
    const auto board = Board<Geometry>::from_stones(Geometry::valid_cell_mask ^ last, 0).value();
    const auto state = json::parse(board_state_prompt(board, Side::first).content);
    EXPECT_EQ(state.at("geometry").at("holes"), 61);
    EXPECT_EQ(state.at("ply"), 60);
    EXPECT_EQ(state.at("legal_moves"), json({60}));
}

} // namespace
} // namespace pretahovana::llm
