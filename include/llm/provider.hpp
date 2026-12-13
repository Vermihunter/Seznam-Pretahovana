#pragma once

#include <llm/inference_request.hpp>
#include <llm/inference_result.hpp>

#include <stdexcept>
#include <stop_token>
#include <utility>

namespace pretahovana::llm {

// Cancellation takes precedence when the caller stopped an already expired request.
inline std::optional<ProviderError>
inference_interruption(std::chrono::steady_clock::time_point deadline, std::stop_token stop) {
    if (stop.stop_requested())
        return ProviderError{ProviderErrorCode::cancelled, "Inference cancelled"};
    if (std::chrono::steady_clock::now() >= deadline) {
        return ProviderError{ProviderErrorCode::deadline_exceeded, "Inference deadline expired"};
    }
    return std::nullopt;
}

// Use one provider per worker. Calls on an instance are sequential. A caller on any
// thread may cancel an individual call through its stop source.
class Provider {
public:
    virtual ~Provider() = default;

    // Run one synchronous request. Only an on-time reply can supply a move.
    [[nodiscard]] InferenceResult infer(const InferenceRequest& request,
                                        std::stop_token stop = {}) {
        if (auto error = inference_interruption(request.deadline, stop)) {
            return {.outcome = std::move(*error)};
        }
        InferenceResult result;
        const auto start = std::chrono::steady_clock::now();
        try {
            result = perform_inference(request, stop);
        } catch (const std::runtime_error&) {
            result.outcome =
                ProviderError{ProviderErrorCode::unavailable, "Provider inference failed"};
        }
        result.request_latency = std::chrono::steady_clock::now() - start;
        if (auto error = inference_interruption(request.deadline, stop)) {
            result.outcome = std::move(*error);
        }
        return result;
    }

private:
    // Implementations must honour stop and the absolute deadline during I/O and retries.
    // Request data and cancellation state are valid only for the duration of this call.
    virtual InferenceResult perform_inference(const InferenceRequest& request,
                                              std::stop_token stop) = 0;
};

} // namespace pretahovana::llm
