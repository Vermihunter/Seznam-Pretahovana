#pragma once

#include <chrono>
#include <cstdint>

namespace pretahovana::http {

// Client-observed time from submitting a turn to resolving its outcome, including retries.
struct SubmissionTiming {
    std::uint64_t count{};
    std::chrono::microseconds total{};
};

} // namespace pretahovana::http
