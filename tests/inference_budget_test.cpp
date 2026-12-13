#include <llm/inference_budget.hpp>

#include <gtest/gtest.h>

#include <thread>

namespace pretahovana::llm {
namespace {
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

class RecordingProvider final : public Provider {
public:
    int calls{};
    Clock::time_point deadline;

private:
    InferenceResult perform_inference(const InferenceRequest& request, std::stop_token) override {
        ++calls;
        deadline = request.deadline;
        return {.outcome = ProviderError{ProviderErrorCode::unavailable, "offline"}};
    }
};

TEST(InferenceBudget, DispatchesOnceWithTheEarlierOfTheCapAndReservedSearchDeadline) {
    const auto start = Clock::now();
    const SearchLimits limits{.deadline = start + 5s};
    RecordingProvider provider;
    for (auto cap : {2s, 8s}) {
        const InferenceBudget budget(limits, cap, start);
        const auto result = budget.infer(provider, [] { return InferenceRequest{}; });
        EXPECT_EQ(provider.deadline, cap == 2s ? start + 2s : limits.deadline - 1ms);
        EXPECT_EQ(std::get<ProviderError>(result.outcome).code, ProviderErrorCode::unavailable);
    }
    EXPECT_EQ(provider.calls, 2);
}

TEST(InferenceBudget, ExpiredOrCancelledWorkSkipsPromptConstruction) {
    const auto now = Clock::now();
    RecordingProvider provider;
    int builds = 0;
    auto build = [&] {
        ++builds;
        return InferenceRequest{};
    };
    // A turn that arrived late, an exhausted local cap, and work that sat in the queue.
    for (const auto& budget : {InferenceBudget({.deadline = now}, 5s, now),
                               InferenceBudget({}, 0ms, now), InferenceBudget({}, 1s, now - 2s)}) {
        const auto result = budget.infer(provider, build);
        EXPECT_EQ(std::get<ProviderError>(result.outcome).code,
                  ProviderErrorCode::deadline_exceeded);
    }
    std::stop_source source;
    source.request_stop();
    const auto stopped = InferenceBudget({}, 5s).infer(provider, build, source.get_token());
    EXPECT_EQ(std::get<ProviderError>(stopped.outcome).code, ProviderErrorCode::cancelled);
    EXPECT_EQ(builds, 0);
    EXPECT_EQ(provider.calls, 0);
}

TEST(InferenceBudget, PromptConstructionCanUseUpTheBudgetBeforeDispatch) {
    const auto start = Clock::now();
    const InferenceBudget budget({}, 50ms, start);
    RecordingProvider provider;
    bool built = false;
    const auto result = budget.infer(provider, [&] {
        built = true;
        std::this_thread::sleep_until(start + 50ms);
        return InferenceRequest{};
    });
    EXPECT_TRUE(built);
    EXPECT_EQ(provider.calls, 0);
    EXPECT_EQ(std::get<ProviderError>(result.outcome).code, ProviderErrorCode::deadline_exceeded);
}

TEST(InferenceBudget, PreservesAnEarlierRequestDeadline) {
    RecordingProvider provider;
    const auto deadline = Clock::now() + 1s;
    const auto result = InferenceBudget({}, 5s).infer(
        provider, [deadline] { return InferenceRequest{.deadline = deadline}; });
    EXPECT_EQ(std::get<ProviderError>(result.outcome).code, ProviderErrorCode::unavailable);
    EXPECT_EQ(provider.calls, 1);
    EXPECT_EQ(provider.deadline, deadline);
}
} // namespace
} // namespace pretahovana::llm
