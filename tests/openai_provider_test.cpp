#include <config/provider_config.hpp>
#include <llm/inference_budget.hpp>
#include <llm/llm_player.hpp>
#include <llm/prompt/board_state_prompt.hpp>
#include <llm/prompt/move_response_schema.hpp>
#include <llm/prompt/move_response_validator.hpp>
#include <llm/prompt/rules_prompt.hpp>
#include <llm/providers/openai_provider.hpp>
#include <tournament/local_game.hpp>

#include <gtest/gtest.h>

#include <cstdlib>

namespace pretahovana::llm {
namespace {
using namespace std::chrono_literals;
using SmallBoard = Board<HexGeometry<1>>;

OpenAIProvider provider() {
    return OpenAIProvider(std::getenv("OPENAI_FIXTURE_ORIGIN"), {},
                          std::getenv("OPENAI_FIXTURE_CA"));
}

InferenceRequest request(const std::string& model, const SmallBoard& board = {}) {
    return {.messages = {rules_prompt<HexGeometry<1>>(), board_state_prompt(board, Side::first)},
            .response_schema = *move_response_schema(board),
            .model = {.name = model, .max_output_tokens = 128}};
}

TEST(OpenAIProviderTest, OnlyUsesHttpsAndDedicatedCredentials) {
    EXPECT_THROW(OpenAIProvider("http://127.0.0.1"), std::invalid_argument);
    ASSERT_EQ(unsetenv("OPENAI_API_KEY"), 0);
    EXPECT_THROW(provider(), std::invalid_argument);
    ASSERT_EQ(setenv("OPENAI_API_KEY", "fixture-openai", 1), 0);
    OpenAIProvider untrusted(std::getenv("OPENAI_FIXTURE_ORIGIN"));
    EXPECT_EQ(std::get<ProviderError>(untrusted.infer(request("success")).outcome).code,
              ProviderErrorCode::unavailable);
}

TEST(OpenAIProviderTest, ExtractsStructuredTextAndChecksItAgainstTheCurrentBoard) {
    SmallBoard board;
    board.play_unchecked(Side::first, Move{0});
    board.play_unchecked(Side::second, Move{1});
    MoveResponseValidator validator(board, Side::first);
    auto client = provider();
    auto result = client.infer(request("success", board));
    ASSERT_TRUE(std::holds_alternative<std::string>(result.outcome));
    const auto text = std::get<std::string>(result.outcome);
    EXPECT_EQ(std::get<Move>(validator.validate(text, board, Side::first)).hole, 3);
    ASSERT_TRUE(result.usage);
    EXPECT_EQ(result.usage->input_tokens, 51);
    EXPECT_EQ(result.usage->output_tokens, 7);

    const auto illegal = client.infer(request("occupied", board));
    EXPECT_EQ(std::get<MoveResponseError>(
                  validator.validate(std::get<std::string>(illegal.outcome), board, Side::first)),
              MoveResponseError::illegal_move);
}

TEST(OpenAIProviderTest, PlaysACompleteLocalGameThroughThePlayerInterface) {
    using Geometry = HexGeometry<1>;
    auto backend = std::make_unique<OpenAIProvider>(
        std::getenv("OPENAI_FIXTURE_ORIGIN"), http::Timeouts{}, std::getenv("OPENAI_FIXTURE_CA"));
    LLMPlayer<Geometry> player(std::move(backend), {.name = "success", .max_output_tokens = 128},
                               2s);
    GreedyPlayer<Geometry> opponent;
    const auto game = run_game<Geometry>(player, opponent);

    ASSERT_TRUE(game.board.is_terminal());
    ASSERT_EQ(game.history.size(), Geometry::board_size);
    EXPECT_FALSE(game.illegal_move_by);
    EXPECT_FALSE(game.timed_out_by);
    EXPECT_EQ(game.history.front().move, Move{3});
    // The fixture keeps replying with hole 3 after it is occupied.
    ASSERT_TRUE(player.last_decision());
    EXPECT_EQ(player.last_decision()->fallback_reason,
              FallbackReason{MoveResponseError::illegal_move});
}

TEST(OpenAIProviderTest, PreservesAvailableCountsWhenTheOtherCountIsMissing) {
    auto client = provider();
    const auto result = client.infer(request("partial-usage"));
    EXPECT_TRUE(std::holds_alternative<std::string>(result.outcome));
    ASSERT_TRUE(result.usage);
    EXPECT_FALSE(result.usage->input_tokens);
    EXPECT_EQ(result.usage->output_tokens, 0u);
}

TEST(OpenAIProviderTest, DistinguishesRefusalIncompleteHttpAndMalformedOutput) {
    auto client = provider();
    for (const auto& [model, code] : {std::pair{"refused", ProviderErrorCode::refused},
                                      {"incomplete", ProviderErrorCode::incomplete},
                                      {"failed", ProviderErrorCode::model_error},
                                      {"unauthorized", ProviderErrorCode::http_error},
                                      {"bad-envelope", ProviderErrorCode::invalid_response},
                                      {"empty", ProviderErrorCode::invalid_response}}) {
        SCOPED_TRACE(model);
        auto result = client.infer(request(model));
        ASSERT_TRUE(std::holds_alternative<ProviderError>(result.outcome));
        const auto& error = std::get<ProviderError>(result.outcome);
        EXPECT_EQ(error.code, code);
        EXPECT_EQ(error.message.find("fixture-openai"), std::string::npos);
        if (code == ProviderErrorCode::incomplete) {
            EXPECT_NE(error.message.find("max_output_tokens"), std::string::npos);
            ASSERT_TRUE(result.usage);
            EXPECT_EQ(result.usage->output_tokens, 128);
        }
    }
}

TEST(OpenAIProviderTest, IdentifiesAnOptionRejectedByTheSelectedModel) {
    const auto config = parse_provider_config({{"provider", "openai"},
                                               {"model", "unsupported-option"},
                                               {"temperature", 0.4},
                                               {"top_p", 0.9},
                                               {"reasoning_effort", "high"},
                                               {"max_output_tokens", 128}});
    auto turn = request(config.model.name);
    turn.model = config.model;
    const auto result = provider().infer(turn);
    const auto& error = std::get<ProviderError>(result.outcome);
    EXPECT_EQ(error.code, ProviderErrorCode::invalid_request);
    EXPECT_NE(error.message.find("temperature"), std::string::npos);
    EXPECT_EQ(error.message.find("fixture-openai"), std::string::npos);
}

TEST(OpenAIProviderTest, BoundsTheTransferByTheMoveDeadline) {
    auto client = provider();
    const auto start = std::chrono::steady_clock::now();
    const InferenceBudget budget({.deadline = start + 250ms}, 5s, start);
    const auto result = budget.infer(client, [] { return request("stall"); });
    EXPECT_EQ(std::get<ProviderError>(result.outcome).code, ProviderErrorCode::deadline_exceeded);
    EXPECT_LT(std::chrono::steady_clock::now() - start, 2s);
}

} // namespace
} // namespace pretahovana::llm
