#include <mock_server/controllers/responses.hpp>
#include <mock_server/middleware/bearer_auth.hpp>

#include <string_view>
#include <strings.h>
#include <utility>

namespace pretahovana::mock_server {

// Challenge requests to protected routes unless their bearer token matches.
void install_bearer_auth(drogon::HttpAppFramework& server, std::string token) {
    server.registerSyncAdvice(
        [token = std::move(token)](const drogon::HttpRequestPtr& req) -> drogon::HttpResponsePtr {
            const auto& path = req->path();
            if (path == "/" || path == "/health" || path == "/rules" || path == "/openapi.json") {
                return nullptr;
            }

            std::string_view header = req->getHeader("authorization");
            const auto space = header.find(' ');
            if (space == 6 && strncasecmp(header.data(), "Bearer", 6) == 0) {
                const auto start = header.find_first_not_of(' ', space);
                if (start != header.npos && header.substr(start) == token) {
                    return nullptr;
                }
            }

            auto response = error_response(drogon::k401Unauthorized, "unauthorized",
                                           "A valid local bearer token is required");
            response->addHeader("WWW-Authenticate", "Bearer");
            return response;
        });
}
} // namespace pretahovana::mock_server
