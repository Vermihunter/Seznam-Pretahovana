#include <llm/move_fallback.hpp>

#include <gtest/gtest.h>

#include <functional>
#include <thread>

namespace pretahovana::llm {
namespace {
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

class StubProvider final : public Provider {
public:
    InferenceResult reply{.outcome = std::string{R"({"move":2})"}};
    std::function<void()> on_call;
    int calls{};

private:
    InferenceResult perform_inference(const InferenceRequest&, std::stop_token) override {
        ++calls;
        if (on_call)
            on_call();
        return reply;
    }
};

class MoveFallback : public ::testing::Test {
protected:
    // First can capture the corner at 0 by playing 5. Hole 2 is also legal.
    Board<> board = Board<>::from_stones((Bitboard{1} << 1) | (Bitboard{1} << 4), 1).value();
    StubProvider provider;
    int prompts{};

    MoveDecision choose(SearchLimits limits = {}, std::stop_token stop = {}) {
        return choose_move_with_fallback(
            board, Side::first, limits, 5s, provider,
            [&] {
                ++prompts;
                return InferenceRequest{};
            },
            stop);
    }

    void expect_fallback(const MoveDecision& decision, FallbackReason reason,
                         Move expected = Move{5}) {
        EXPECT_EQ(decision.move, expected);
        EXPECT_EQ(decision.source(), MoveSource::fallback);
        EXPECT_EQ(decision.fallback_reason, reason);
    }
};

TEST_F(MoveFallback, UsesLegalModelChoiceEvenWhenItMatchesGreedy) {
    for (auto hole : {2, 5}) {
        provider.reply.outcome = nlohmann::json{{"move", hole}}.dump();
        const auto decision = choose();
        EXPECT_EQ(decision.move, Move{static_cast<std::uint8_t>(hole)});
        EXPECT_EQ(decision.source(), MoveSource::model);
        EXPECT_FALSE(decision.fallback_reason);
    }
    EXPECT_EQ(provider.calls, 2);
}

TEST_F(MoveFallback, InvalidReplyUsesGreedyAndPreservesValidationReason) {
    for (const auto& [text, reason] : {std::pair{"broken", MoveResponseError::invalid_json},
                                       {R"({"move":"5"})", MoveResponseError::invalid_format},
                                       {R"({"move":0})", MoveResponseError::illegal_move},
                                       {R"({"move":99})", MoveResponseError::illegal_move}}) {
        SCOPED_TRACE(text);
        provider.reply.outcome = std::string{text};
        expect_fallback(choose(), reason);
    }
}

TEST_F(MoveFallback, RefusalAndProviderFailuresKeepTheirReason) {
    for (auto reason :
         {ProviderErrorCode::refused, ProviderErrorCode::incomplete, ProviderErrorCode::unavailable,
          ProviderErrorCode::http_error, ProviderErrorCode::model_error,
          ProviderErrorCode::invalid_request, ProviderErrorCode::invalid_response,
          ProviderErrorCode::deadline_exceeded, ProviderErrorCode::cancelled}) {
        provider.reply.outcome = ProviderError{reason, "fixture failure"};
        expect_fallback(choose(), reason);
    }
}

TEST_F(MoveFallback, TransportExceptionStillReturnsALegalMove) {
    provider.on_call = [] { throw std::runtime_error("transport failed"); };
    expect_fallback(choose(), ProviderErrorCode::unavailable);
    EXPECT_EQ(provider.calls, 1);
}

TEST_F(MoveFallback, CancellationBeforeAndDuringInferenceUsesFallback) {
    std::stop_source before;
    before.request_stop();
    expect_fallback(choose({}, before.get_token()), ProviderErrorCode::cancelled);
    EXPECT_EQ(prompts, 0);
    EXPECT_EQ(provider.calls, 0);

    std::stop_source during;
    provider.on_call = [&] { during.request_stop(); };
    expect_fallback(choose({}, during.get_token()), ProviderErrorCode::cancelled);
    EXPECT_EQ(provider.calls, 1);
}

TEST_F(MoveFallback, ExpiredTurnReturnsFirstLegalHoleWithoutPreparingARequest) {
    expect_fallback(choose({.deadline = Clock::time_point::min()}),
                    ProviderErrorCode::deadline_exceeded, Move{2});
    EXPECT_EQ(prompts, 0);
    EXPECT_EQ(provider.calls, 0);
}

TEST_F(MoveFallback, LateReplyUsesTheCaptureFoundBeforeTheProviderRan) {
    const auto deadline = Clock::now() + 100ms;
    provider.on_call = [deadline] { std::this_thread::sleep_until(deadline); };
    // A greedy search started after this call could only return the first legal hole, 2.
    expect_fallback(choose({.deadline = deadline}), ProviderErrorCode::deadline_exceeded);
    EXPECT_EQ(provider.calls, 1);
}

TEST_F(MoveFallback, ChangedPositionDiscardsBothTheReplyAndTheOldFallback) {
    provider.on_call = [&] { board.play_unchecked(Side::second, Move{5}); };
    const auto decision = choose();
    const auto current = GreedyPlayer<>{}.choose_move(board, Side::first, {}).move.value();
    EXPECT_NE(current, Move{5});
    expect_fallback(decision, MoveResponseError::stale_position, current);
}

TEST_F(MoveFallback, BoardFilledDuringInferenceReturnsNoMove) {
    provider.on_call = [&] { board = Board<>::from_stones(valid_cell_mask, 0).value(); };
    const auto decision = choose();
    EXPECT_EQ(decision.source(), MoveSource::terminal);
    EXPECT_FALSE(decision.move);
    EXPECT_FALSE(decision.fallback_reason);
}

TEST_F(MoveFallback, FullBoardReturnsNoMoveAndSkipsTheRequest) {
    board = Board<>::from_stones(valid_cell_mask, 0).value();
    const auto decision = choose();
    EXPECT_FALSE(decision.move);
    EXPECT_EQ(decision.source(), MoveSource::terminal);
    EXPECT_FALSE(decision.fallback_reason);
    EXPECT_EQ(prompts, 0);
    EXPECT_EQ(provider.calls, 0);
}

} // namespace
} // namespace pretahovana::llm
