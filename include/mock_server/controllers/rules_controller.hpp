#pragma once
#include <mock_server/middleware/network_delay_middleware.hpp>
#include <mock_server/sessions/move_timing.hpp>

#include <drogon/HttpSimpleController.h>
#include <nlohmann/json.hpp>
namespace pretahovana::mock_server {
class RulesController final : public drogon::HttpSimpleController<RulesController, false> {
public:
    explicit RulesController(MoveTiming timing);

    PATH_LIST_BEGIN
    PATH_ADD("/rules", drogon::Get, NetworkDelayMiddleware::classTypeName());
    PATH_LIST_END

    void asyncHandleHttpRequest(const drogon::HttpRequestPtr&,
                                drogon::AdviceCallback&& reply) override;

private:
    nlohmann::json payload_;
};
} // namespace pretahovana::mock_server
