#pragma once

#include <chrono>

namespace pretahovana::protocol {

// Local clock readings taken together when the HTTP response arrives.
struct ReceiptTime {
    std::chrono::steady_clock::time_point steady;
    std::chrono::system_clock::time_point wall;
};

} // namespace pretahovana::protocol
