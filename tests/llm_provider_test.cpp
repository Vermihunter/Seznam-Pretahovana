#include <llm/provider.hpp>
#include <players/player.hpp>

#include <gtest/gtest.h>

#include <functional>
#include <thread>

namespace pretahovana::llm {
namespace {

using namespace std::chrono_literals;

// A local provider keeps the contract tests independent of HTTP and credentials.
class EchoProvider final : public Provider {
public:
    int calls{};
    std::stop_token last_stop;
    std::function<void()> before_return;

private:
    InferenceResult perform_inference(const InferenceRequest& request,
                                      std::stop_token stop) override {
        ++calls;
        last_stop = stop;
        if (before_return)
            before_return();
        return {
            .outcome = request.messages.back().content, .usage = TokenUsage{3, 5}, .latency = 7ms};
    }
};

TEST(LlmProvider, ForwardsTheCallersStopTokenAndReturnsProviderMetadata) {
    EchoProvider provider;
    std::stop_source source;
    InferenceRequest request{.messages = {{Role::user, "hello"}}};

    auto result = provider.infer(request, source.get_token());
    EXPECT_EQ(provider.last_stop, source.get_token());
    ASSERT_TRUE(result.usage);
    EXPECT_EQ(result.usage->input_tokens, 3);
    EXPECT_EQ(result.usage->output_tokens, 5);
    EXPECT_EQ(result.latency, 7ms);
}

TEST(LlmProvider, ExpiredSearchDeadlineSkipsInference) {
    SearchLimits limits{.deadline = std::chrono::steady_clock::now() - 1s};
    InferenceRequest request{.messages = {{Role::user, "choose a move"}},
                             .deadline = limits.deadline};
    EchoProvider provider;

    auto result = provider.infer(request);
    ASSERT_TRUE(std::holds_alternative<ProviderError>(result.outcome));
    EXPECT_EQ(std::get<ProviderError>(result.outcome).code, ProviderErrorCode::deadline_exceeded);
    EXPECT_EQ(provider.calls, 0);
}

TEST(LlmProvider, CancellingOneRequestLeavesTheNextRequestUsable) {
    EchoProvider provider;
    std::stop_source first;
    first.request_stop();
    InferenceRequest request{.messages = {{Role::user, R"({"hole":3})"}}};

    auto cancelled = provider.infer(request, first.get_token());
    ASSERT_TRUE(std::holds_alternative<ProviderError>(cancelled.outcome));
    EXPECT_EQ(std::get<ProviderError>(cancelled.outcome).code, ProviderErrorCode::cancelled);
    EXPECT_EQ(provider.calls, 0);

    auto next = provider.infer(request);
    ASSERT_TRUE(std::holds_alternative<std::string>(next.outcome));
    EXPECT_EQ(std::get<std::string>(next.outcome), R"({"hole":3})");
}

TEST(LlmProvider, DiscardsAReplyThatFinishedDecodingAtTheDeadline) {
    EchoProvider provider;
    const auto deadline = std::chrono::steady_clock::now() + 50ms;
    InferenceRequest request{.messages = {{Role::user, "move"}}, .deadline = deadline};
    provider.before_return = [deadline] { std::this_thread::sleep_until(deadline); };

    const auto result = provider.infer(request);
    ASSERT_TRUE(std::holds_alternative<ProviderError>(result.outcome));
    EXPECT_EQ(std::get<ProviderError>(result.outcome).code, ProviderErrorCode::deadline_exceeded);
    EXPECT_EQ(provider.calls, 1);
}

TEST(LlmProvider, DiscardsAReplyCancelledWhileDecoding) {
    EchoProvider provider;
    std::stop_source source;
    provider.before_return = [&] { source.request_stop(); };
    InferenceRequest request{.messages = {{Role::user, "move"}}};
    const auto result = provider.infer(request, source.get_token());
    ASSERT_TRUE(std::holds_alternative<ProviderError>(result.outcome));
    EXPECT_EQ(std::get<ProviderError>(result.outcome).code, ProviderErrorCode::cancelled);
}

} // namespace
} // namespace pretahovana::llm
