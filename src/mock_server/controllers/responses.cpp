#include <mock_server/controllers/responses.hpp>
#include <protocol/json/error.hpp>

#include <utility>

namespace pretahovana::mock_server {

// Set the JSON content type for every mock endpoint.
drogon::HttpResponsePtr json_response(drogon::HttpStatusCode status, const nlohmann::json& body) {
    auto response = drogon::HttpResponse::newHttpResponse();
    response->setStatusCode(status);
    response->setContentTypeCode(drogon::CT_APPLICATION_JSON);
    response->setBody(body.dump());
    return response;
}

// Use the protocol serializer so absent recovery fields stay omitted.
drogon::HttpResponsePtr error_response(drogon::HttpStatusCode status, std::string code,
                                       std::string message) {
    return json_response(status,
                         protocol::Error{.error = std::move(code), .message = std::move(message)});
}

// Unknown routes have their own error code in the mock API.
drogon::HttpResponsePtr http_error(drogon::HttpStatusCode status) {
    if (status == drogon::k404NotFound) {
        return error_response(status, "not_found", "Unknown route");
    }

    return error_response(status, "http_error", "Request failed");
}

} // namespace pretahovana::mock_server
