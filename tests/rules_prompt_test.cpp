#include <llm/prompt/rules_prompt.hpp>

#include <gtest/gtest.h>

namespace pretahovana::llm {
namespace {

TEST(RulesPrompt, SmallBoardUsesItsOwnNumberingAndNeighbours) {
    const auto prompt = rules_prompt<HexGeometry<1>>();
    EXPECT_EQ(prompt.role, Role::system);
    EXPECT_TRUE(prompt.content.starts_with("Přetahovaná rules-v1\n"));
    EXPECT_NE(prompt.content.find("7 holes"), std::string::npos);
    EXPECT_TRUE(prompt.content.ends_with("0 (0,-1) -> 1 2 3\n"
                                         "1 (1,-1) -> 0 3 4\n"
                                         "2 (-1,0) -> 0 3 5\n"
                                         "3 (0,0) -> 0 1 2 4 5 6\n"
                                         "4 (1,0) -> 1 3 6\n"
                                         "5 (-1,1) -> 2 3 6\n"
                                         "6 (0,1) -> 3 4 5\n"));
}

TEST(RulesPrompt, CompetitionCornerUsesTheSameFlipThresholdAsTheInterior) {
    const auto text = rules_prompt().content;
    EXPECT_NE(text.find("37 holes"), std::string::npos);
    // Enemy on 0, friendly stones on 4 and 5: placing on 1 reaches the threshold.
    EXPECT_NE(text.find("\n0 (0,-3) -> 1 4 5\n"), std::string::npos);
    EXPECT_NE(text.find("at least three of your stones, including the newly placed stone"),
              std::string::npos);
    EXPECT_NE(text.find("same threshold at edges and corners"), std::string::npos);
}

TEST(RulesPrompt, SpecifiesTheMoveResponseFormat) {
    const auto text = rules_prompt().content;
    EXPECT_NE(text.find("Reply only with one JSON object"), std::string::npos);
    EXPECT_NE(
        text.find(R"(Its only field is "move", an integer from the current list of legal holes)"),
        std::string::npos);
}

TEST(RulesPrompt, ExplainsSimultaneousFlipsAndFinalStoneObjective) {
    const auto text = rules_prompt().content;
    EXPECT_NE(text.find("adjacent to the newly placed stone"), std::string::npos);
    EXPECT_NE(text.find("before flipping any stones"), std::string::npos);
    EXPECT_NE(text.find("simultaneously"), std::string::npos);
    EXPECT_NE(text.find("cannot trigger further flips"), std::string::npos);
    EXPECT_NE(text.find("Maximize your final stone count"), std::string::npos);
}

} // namespace
} // namespace pretahovana::llm
