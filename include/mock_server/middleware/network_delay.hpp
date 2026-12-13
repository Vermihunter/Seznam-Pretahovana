#pragma once

#include <chrono>
#include <mutex>
#include <random>

namespace pretahovana::mock_server {

struct NetworkDelayConfig {
    std::chrono::milliseconds request{};
    std::chrono::milliseconds response{};
    std::chrono::milliseconds jitter{};
    std::chrono::milliseconds spike{};
    unsigned spike_percent = 0;
    unsigned seed = 0;
};

struct RequestDelays {
    std::chrono::milliseconds inbound;
    std::chrono::milliseconds outbound;
};

// Draw both legs together so response completion order does not affect the sequence.
class NetworkDelaySampler {
public:
    explicit NetworkDelaySampler(NetworkDelayConfig config)
        : config_(config), random_(config.seed) {}

    RequestDelays next() {
        std::lock_guard lock(mutex_);
        return {sample(config_.request), sample(config_.response)};
    }

    bool enabled() const {
        return config_.request.count() || config_.response.count() || config_.jitter.count() ||
               (config_.spike.count() && config_.spike_percent);
    }

private:
    std::chrono::milliseconds sample(std::chrono::milliseconds delay) {
        if (config_.jitter.count() > 0) {
            std::uniform_int_distribution<std::int64_t> jitter(0, config_.jitter.count());
            delay += std::chrono::milliseconds(jitter(random_));
        }
        if (config_.spike_percent > 0 &&
            std::uniform_int_distribution<unsigned>(1, 100)(random_) <= config_.spike_percent) {
            delay += config_.spike;
        }
        return delay;
    }

    NetworkDelayConfig config_;
    std::mt19937 random_;
    std::mutex mutex_;
};

} // namespace pretahovana::mock_server
