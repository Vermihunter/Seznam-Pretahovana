#include <mock_server/controllers/responses.hpp>
#include <mock_server/middleware/network_delay_middleware.hpp>

#include <drogon/HttpSimpleController.h>
#include <nlohmann/json.hpp>

namespace pretahovana::mock_server {

class HealthController final : public drogon::HttpSimpleController<HealthController> {
public:
    PATH_LIST_BEGIN
    PATH_ADD("/health", drogon::Get, NetworkDelayMiddleware::classTypeName());
    PATH_LIST_END

    void asyncHandleHttpRequest(const drogon::HttpRequestPtr&,
                                drogon::AdviceCallback&& reply) override;
};

void HealthController::asyncHandleHttpRequest(const drogon::HttpRequestPtr&,
                                              drogon::AdviceCallback&& reply) {
    reply(json_response(drogon::k200OK, {{"status", "ok"}}));
}

} // namespace pretahovana::mock_server
