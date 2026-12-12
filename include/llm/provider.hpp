#pragma once

#include <llm/inference_request.hpp>
#include <llm/inference_result.hpp>

#include <stop_token>

namespace pretahovana::llm {

// Use one provider per worker. Calls on an instance are sequential. A caller on any
// thread may cancel an individual call through its stop source.
class Provider {
public:
    virtual ~Provider() = default;

    // Run one inference synchronously, skipping provider work for a stopped or expired request.
    [[nodiscard]] InferenceResult infer(const InferenceRequest& request, std::stop_token stop = {}) {
        if (stop.stop_requested()) {
            return {.outcome = ProviderError{ProviderErrorCode::cancelled, "Inference cancelled"}};
        }
        if (std::chrono::steady_clock::now() >= request.deadline) {
            return {.outcome = ProviderError{ProviderErrorCode::deadline_exceeded, "Inference deadline expired"}};
        }
        return perform_inference(request, stop);
    }

private:
    // Implementations must honour stop and the absolute deadline during I/O and retries.
    // Request data and cancellation state are valid only for the duration of this call.
    virtual InferenceResult perform_inference(const InferenceRequest& request, std::stop_token stop) = 0;
};

} // namespace pretahovana::llm
