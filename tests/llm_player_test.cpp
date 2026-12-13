#include <llm/llm_player.hpp>

#include <gtest/gtest.h>

namespace pretahovana::llm {
namespace {
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;
using Geometry = HexGeometry<1>;

class RecordingProvider final : public Provider {
public:
    std::vector<InferenceRequest> requests;
    std::string answer = R"({"move":6})";

private:
    InferenceResult perform_inference(const InferenceRequest& request, std::stop_token) override {
        requests.push_back(request);
        return {.outcome = answer};
    }
};

TEST(LLMPlayerTest, SendsOnlyRulesAndCurrentPositionWithLegalMoveSchema) {
    auto provider = std::make_unique<RecordingProvider>();
    const auto& requests = provider->requests;
    ModelConfig model{.name = "local-test", .temperature = 0.25, .max_output_tokens = 32};
    LLMPlayer<Geometry> player(std::move(provider), model, 2s);
    IPlayer<Geometry>& strategy = player;
    const auto board = Board<Geometry>::from_stones(1, 2).value();
    const auto deadline = Clock::now() + 1s;

    for (Side side : {Side::first, Side::second}) {
        const auto result =
            strategy.choose_move(board, side, {.deadline = deadline, .node_limit = 1});
        ASSERT_EQ(result.move, Move{6});
        EXPECT_EQ(result.nodes_visited, 1u);
        EXPECT_GT(result.elapsed, Clock::duration::zero());
        ASSERT_TRUE(player.last_decision());
        EXPECT_EQ(player.last_decision()->source(), MoveSource::model);

        ASSERT_FALSE(requests.empty());
        const auto& request = requests.back();
        ASSERT_EQ(request.messages.size(), 2u);
        EXPECT_EQ(request.messages[0].role, Role::system);
        EXPECT_EQ(request.messages[0].content, rules_prompt<Geometry>().content);
        EXPECT_EQ(request.messages[1].role, Role::user);
        EXPECT_EQ(request.messages[1].content, board_state_prompt(board, side).content);
        EXPECT_EQ(request.response_schema, move_response_schema(board).value());
        EXPECT_EQ(request.model.name, model.name);
        EXPECT_EQ(request.model.temperature, model.temperature);
        EXPECT_EQ(request.model.max_output_tokens, model.max_output_tokens);
        EXPECT_LT(request.deadline, deadline);
    }
    EXPECT_EQ(requests.size(), 2u);
    EXPECT_EQ(board.first_stones(), 1u);
    EXPECT_EQ(board.second_stones(), 2u);
}

TEST(LLMPlayerTest, ZeroNodesExpiredTurnsAndFullBoardsSkipInference) {
    auto provider = std::make_unique<RecordingProvider>();
    const auto& requests = provider->requests;
    LLMPlayer<> player(std::move(provider), {.name = "local-test"}, 1s);
    // Greedy could capture at 5. The first legal move, 2, requires no search.
    const auto board = Board<>::from_stones((Bitboard{1} << 1) | (Bitboard{1} << 4), 1).value();

    const auto zero = player.choose_move(board, Side::first, {.node_limit = 0});
    EXPECT_EQ(zero.move, Move{2});
    EXPECT_EQ(zero.nodes_visited, 0u);
    EXPECT_EQ(player.last_decision()->fallback_reason,
              FallbackReason{SearchLimitReason::node_limit});

    const auto expired =
        player.choose_move(board, Side::first, {.deadline = Clock::time_point::min()});
    EXPECT_EQ(expired.move, Move{2});
    EXPECT_EQ(expired.nodes_visited, 0u);
    EXPECT_EQ(player.last_decision()->fallback_reason,
              FallbackReason{ProviderErrorCode::deadline_exceeded});

    const auto full = Board<>::from_stones(valid_cell_mask, 0).value();
    const auto terminal = player.choose_move(full, Side::second, {});
    EXPECT_FALSE(terminal.move);
    EXPECT_EQ(terminal.nodes_visited, 0u);
    EXPECT_EQ(player.last_decision()->source(), MoveSource::terminal);
    EXPECT_TRUE(requests.empty());
}

TEST(LLMPlayerTest, ResetClearsOnlyThisPlayersDecision) {
    auto provider = std::make_unique<RecordingProvider>();
    provider->answer = R"({"move":0})";
    LLMPlayer<Geometry> first(std::move(provider), {.name = "first"}, 1s);
    LLMPlayer<Geometry> second(std::make_unique<RecordingProvider>(), {.name = "second"}, 1s);
    const auto board = Board<Geometry>::from_stones(1, 2).value();
    EXPECT_FALSE(first.last_decision());
    EXPECT_FALSE(second.last_decision());

    const auto fallback = first.choose_move(board, Side::first, {});
    EXPECT_EQ(fallback.move, (GreedyPlayer<Geometry>{}.choose_move(board, Side::first, {}).move));
    EXPECT_EQ(first.last_decision()->fallback_reason,
              FallbackReason{MoveResponseError::illegal_move});
    EXPECT_EQ(second.choose_move(board, Side::second, {}).move, Move{6});

    first.reset();
    EXPECT_FALSE(first.last_decision());
    EXPECT_EQ(second.last_decision()->source(), MoveSource::model);
    EXPECT_EQ(first.choose_move({}, Side::first, {}).move, Move{0});
    EXPECT_EQ(first.last_decision()->source(), MoveSource::model);
}

TEST(LLMPlayerTest, RequiresAProvider) {
    EXPECT_THROW((LLMPlayer<>(nullptr, {.name = "local-test"}, 1s)), std::invalid_argument);
}

} // namespace
} // namespace pretahovana::llm
