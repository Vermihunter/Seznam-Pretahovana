#include "server.hpp"

#include <drogon/HttpAppFramework.h>
#include <protocol/json/error.hpp>

#include <iostream>

namespace pretahovana::mock_server {
namespace {
drogon::HttpResponsePtr json_response(drogon::HttpStatusCode status, const nlohmann::json& body) {
    auto response = drogon::HttpResponse::newHttpResponse();
    response->setStatusCode(status);
    response->setContentTypeCode(drogon::CT_APPLICATION_JSON);
    response->setBody(body.dump());
    return response;
}
} // namespace

void configure_server(drogon::HttpAppFramework& server, const Options& options) {
    server.addListener(options.address, options.port).setFileTypes({});
    server.registerHandler("/health", [](const drogon::HttpRequestPtr&, drogon::AdviceCallback&& reply) {
        reply(json_response(drogon::k200OK, {{"status", "ok"}}));
    }, {drogon::Get});
    server.setCustomErrorHandler([](drogon::HttpStatusCode status) {
        pretahovana::protocol::Error error{};
        error.error = status == drogon::k404NotFound ? "not_found" : "http_error";
        error.message = status == drogon::k404NotFound ? "Unknown route" : "Request failed";
        return json_response(status, error);
    });
    server.registerBeginningAdvice([&server] {
        std::cout << "Listening on " << server.getListeners().at(0).toIpPort() << std::endl;
    });
}

} // namespace pretahovana::mock_server
