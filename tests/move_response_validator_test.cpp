#include <llm/prompt/move_response_validator.hpp>

#include <gtest/gtest.h>

namespace pretahovana::llm {
namespace {

using SmallBoard = Board<HexGeometry<1>>;

TEST(MoveResponseValidator, ReturnsLegalMoveWithoutPlayingIt) {
    auto board = SmallBoard::from_stones(1, 2).value();
    MoveResponseValidator validator(board, Side::first);

    auto result = validator.validate(" \n{ \"move\" : 6 }\t", board, Side::first);
    ASSERT_TRUE(std::holds_alternative<Move>(result));
    EXPECT_EQ(std::get<Move>(result).hole, 6);
    EXPECT_EQ(board.first_stones(), 1u);
    EXPECT_EQ(board.second_stones(), 2u);
}

TEST(MoveResponseValidator, RequiresOneCompleteJsonDocument) {
    SmallBoard board;
    MoveResponseValidator validator(board, Side::first);
    for (auto text : {"", "{", "{\"move\":2} trailing", "{\"move\":2}{\"move\":4}",
                      "```json\n{\"move\":2}\n```"}) {
        SCOPED_TRACE(text);
        EXPECT_EQ(std::get<MoveResponseError>(validator.validate(text, board, Side::first)),
                  MoveResponseError::invalid_json);
    }
    const std::string embedded_null = std::string("{\"move\":1}") + '\0' + "extra";
    EXPECT_EQ(std::get<MoveResponseError>(validator.validate(embedded_null, board, Side::first)),
              MoveResponseError::invalid_json);
}

TEST(MoveResponseValidator, RejectsInvalidShapeAndAmbiguousKeys) {
    SmallBoard board;
    MoveResponseValidator validator(board, Side::first);
    for (auto text :
         {"[]", "{}", R"({"hole":3})", R"({"move":true})", R"({"move":"3"})", R"({"move":2.5})",
          R"({"move":3,"why":"corner"})", R"({"move":2,"move":3})"}) {
        SCOPED_TRACE(text);
        EXPECT_EQ(std::get<MoveResponseError>(validator.validate(text, board, Side::first)),
                  MoveResponseError::invalid_format);
    }
}

TEST(MoveResponseValidator, ChecksTheIndexBeforeNarrowingAndRequiresAnEmptyHole) {
    auto board = SmallBoard::from_stones(1, 2).value();
    MoveResponseValidator validator(board, Side::first);
    for (auto text : {R"({"move":0})", R"({"move":1})", R"({"move":-1})", R"({"move":7})",
                      R"({"move":258})", R"({"move":18446744073709551615})"}) {
        SCOPED_TRACE(text);
        EXPECT_EQ(std::get<MoveResponseError>(validator.validate(text, board, Side::first)),
                  MoveResponseError::illegal_move);
    }
    EXPECT_TRUE(std::holds_alternative<MoveResponseError>(
        validator.validate(R"({"move":18446744073709551616})", board, Side::first)));
}

TEST(MoveResponseValidator, RejectsChangesToTheBoardOrMovingSideEvenIfTheHoleIsStillLegal) {
    SmallBoard board;
    MoveResponseValidator validator(board, Side::first);
    EXPECT_EQ(std::get<MoveResponseError>(validator.validate(R"({"move":6})", board, Side::second)),
              MoveResponseError::stale_position);

    ASSERT_EQ(board.play(Side::first, Move{0}), Side::second);
    ASSERT_EQ(board.play(Side::second, Move{1}), Side::first);
    EXPECT_EQ(std::get<MoveResponseError>(validator.validate(R"({"move":6})", board, Side::first)),
              MoveResponseError::stale_position);
}

} // namespace
} // namespace pretahovana::llm
