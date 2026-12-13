#include <mock_server/controllers/responses.hpp>
#include <protocol/json/error.hpp>

namespace pretahovana::mock_server {
drogon::HttpResponsePtr json_response(drogon::HttpStatusCode status, const nlohmann::json& body) {
    auto response = drogon::HttpResponse::newHttpResponse();
    response->setStatusCode(status);
    response->setContentTypeCode(drogon::CT_APPLICATION_JSON);
    response->setBody(body.dump());
    return response;
}

drogon::HttpResponsePtr http_error(drogon::HttpStatusCode status) {
    pretahovana::protocol::Error error{};
    error.error = status == drogon::k404NotFound ? "not_found" : "http_error";
    error.message = status == drogon::k404NotFound ? "Unknown route" : "Request failed";
    return json_response(status, error);
}
} // namespace pretahovana::mock_server
