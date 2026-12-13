#include <mock_server/controllers/responses.hpp>
#include <mock_server/middleware/move_fault_middleware.hpp>

#include <nlohmann/json.hpp>

namespace pretahovana::mock_server {

MoveFault MoveFaultMiddleware::next_step() {
    if (steps_.empty())
        return MoveFault::pass;
    std::lock_guard lock(mutex_);
    if (cursor_ == steps_.size())
        return MoveFault::pass;
    return steps_[cursor_++];
}

void MoveFaultMiddleware::invoke(const drogon::HttpRequestPtr& req,
                                 drogon::MiddlewareNextCallback&& next,
                                 drogon::MiddlewareCallback&& reply) {
    switch (next_step()) {
    case MoveFault::pass:
        next(std::move(reply));
        return;
    case MoveFault::unavailable:
        reply(
            json_response(drogon::k503ServiceUnavailable,
                          {{"error", "unavailable"}, {"message", "Simulated transient failure"}}));
        return;
    case MoveFault::malformed: {
        auto response = drogon::HttpResponse::newHttpResponse();
        response->setContentTypeCode(drogon::CT_APPLICATION_JSON);
        response->setBody("{");
        reply(response);
        return;
    }
    case MoveFault::drop:
        next([req, reply = std::move(reply)](const drogon::HttpResponsePtr& response) {
            if (response->statusCode() == drogon::k200OK) {
                if (auto connection = req->getConnectionPtr().lock())
                    connection->forceClose();
                return;
            }
            reply(response);
        });
    }
}

} // namespace pretahovana::mock_server
