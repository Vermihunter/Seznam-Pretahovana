#pragma once

#include <drogon/HttpAppFramework.h>

namespace pretahovana::mock_server {

// Install the token check before routing so new endpoints are protected by default.
void install_bearer_auth(drogon::HttpAppFramework& server, std::string token);

} // namespace pretahovana::mock_server
