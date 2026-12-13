#pragma once

#include <drogon/HttpResponse.h>
#include <nlohmann/json_fwd.hpp>

#include <string>

namespace pretahovana::mock_server {

// Serialize a protocol payload with the requested HTTP status.
drogon::HttpResponsePtr json_response(drogon::HttpStatusCode status, const nlohmann::json& body);

// Return a protocol error that carries only a code and a message.
drogon::HttpResponsePtr error_response(drogon::HttpStatusCode status, std::string code,
                                       std::string message);

// Supply a protocol envelope for errors raised by the HTTP framework.
drogon::HttpResponsePtr http_error(drogon::HttpStatusCode status);

} // namespace pretahovana::mock_server
