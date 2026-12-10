#pragma once

#include <cstdint>
#include <string>

namespace drogon {
class HttpAppFramework;
}

namespace pretahovana::mock_server {

struct Options {
    std::string address = "127.0.0.1";
    std::uint16_t port = 8080;
};

void configure_server(drogon::HttpAppFramework& server, const Options& options);

} // namespace pretahovana::mock_server
