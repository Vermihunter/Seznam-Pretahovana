#pragma once

#include <chrono>

namespace pretahovana::http {

struct Timeouts {
    std::chrono::milliseconds connect{2000};
    std::chrono::milliseconds total{5000};
};

// Load the process-wide client settings once, before workers start requests.
Timeouts client_timeouts();

} // namespace pretahovana::http
