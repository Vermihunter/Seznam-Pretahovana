#pragma once

#include <chrono>

namespace pretahovana::mock_server {

struct MoveTiming {
    std::chrono::milliseconds limit{5000};
    std::chrono::milliseconds grace{1000};
};

} // namespace pretahovana::mock_server
