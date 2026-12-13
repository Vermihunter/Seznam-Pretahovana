#include <llm/prompt/move_response_schema.hpp>

#include <gtest/gtest.h>

namespace pretahovana::llm {
namespace {

using nlohmann::json;

TEST(MoveResponseSchema, RequiresExactlyOneIntegerMoveFromTheLegalHoles) {
    Board<HexGeometry<1>> board;
    ASSERT_EQ(board.play(Side::first, Move{2}), Side::second);
    ASSERT_EQ(board.play(Side::second, Move{4}), Side::first);

    const auto schema = move_response_schema(board);
    ASSERT_TRUE(schema);
    const json expected = {
        {"type", "object"},
        {"properties", {{"move", {{"type", "integer"}, {"enum", {0, 1, 3, 5, 6}}}}}},
        {"required", {"move"}},
        {"additionalProperties", false},
    };
    EXPECT_EQ(*schema, expected);
}

TEST(MoveResponseSchema, SingleRemainingHoleIsStillAnIntegerEnum) {
    using Geometry = HexGeometry<4>;
    const auto board =
        Board<Geometry>::from_stones(0, Geometry::valid_cell_mask ^ (Bitboard{1} << 60)).value();
    const auto schema = move_response_schema(board);
    ASSERT_TRUE(schema);
    EXPECT_EQ(schema->at("properties").at("move").at("enum"), json::array({60}));
}

TEST(MoveResponseSchema, ProviderWithoutIntegerEnumsKeepsTheObjectContract) {
    const auto schema = move_response_schema(Board<>{}, IntegerEnumSupport::unsupported);
    ASSERT_TRUE(schema);
    EXPECT_EQ(schema->at("properties"), json({{"move", {{"type", "integer"}}}}));
    EXPECT_EQ(schema->at("required"), json::array({"move"}));
    EXPECT_EQ(schema->at("additionalProperties"), false);
}

TEST(MoveResponseSchema, FullBoardHasNoSchemaInEitherMode) {
    const auto full = Board<>::from_stones(CompetitionGeometry::valid_cell_mask, 0).value();
    EXPECT_FALSE(move_response_schema(full));
    EXPECT_FALSE(move_response_schema(full, IntegerEnumSupport::unsupported));
}

} // namespace
} // namespace pretahovana::llm
