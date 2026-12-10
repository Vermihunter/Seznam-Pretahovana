#pragma once

#include <drogon/HttpResponse.h>
#include <nlohmann/json_fwd.hpp>

namespace pretahovana::mock_server {

drogon::HttpResponsePtr json_response(drogon::HttpStatusCode status, const nlohmann::json& body);
drogon::HttpResponsePtr http_error(drogon::HttpStatusCode status);

} // namespace pretahovana::mock_server
