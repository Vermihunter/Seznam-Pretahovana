#pragma once

#include <chrono>
#include <string>

namespace pretahovana::mock_server {

// Format an API timestamp in UTC with millisecond precision.
std::string timestamp(std::chrono::system_clock::time_point time);

} // namespace pretahovana::mock_server
