#pragma once

#include <mock_server/move_timing.hpp>
#include <cstdint>
#include <string>

namespace drogon {
class HttpAppFramework;
}

namespace pretahovana::mock_server {

struct Options {
    std::string address = "127.0.0.1";
    std::uint16_t port = 8080;
    std::string opponent = "greedy";
    MoveTiming timing;
    std::string test_token = "local-test-token";
};

void configure_server(drogon::HttpAppFramework& server, const Options& options);

} // namespace pretahovana::mock_server
