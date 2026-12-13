#pragma once

#include <llm/provider.hpp>
#include <players/player.hpp>

namespace pretahovana::llm {

// Create the budget at turn receipt, before queueing work or preparing the prompt.
// A remote game's SearchLimits already excludes the client's submission reserve.
class InferenceBudget {
    using Clock = std::chrono::steady_clock;

public:
    InferenceBudget(SearchLimits limits, Clock::duration max_duration,
                    Clock::time_point start = Clock::now()) {
        limits.reserve_return_time(start); // Leave time to return the legal fallback.
        deadline_ = limits.deadline;
        const auto cap = std::max(max_duration, Clock::duration::zero());
        if (start <= Clock::time_point::max() - cap) {
            deadline_ = std::min(deadline_, start + cap);
        }
    }

    // Check the same deadline again after validating the returned move.
    [[nodiscard]] std::optional<ProviderError> interruption(std::stop_token stop = {}) const {
        return inference_interruption(deadline_, stop);
    }

    // Build the request only if time remains. The provider rechecks after construction.
    template <class BuildRequest>
    [[nodiscard]] InferenceResult infer(Provider& provider, BuildRequest build_request,
                                        std::stop_token stop = {}) const {
        if (auto error = interruption(stop)) {
            return {.outcome = std::move(*error)};
        }
        auto request = build_request();
        request.deadline = std::min(request.deadline, deadline_);
        return provider.infer(request, stop);
    }

private:
    Clock::time_point deadline_;
};

} // namespace pretahovana::llm
