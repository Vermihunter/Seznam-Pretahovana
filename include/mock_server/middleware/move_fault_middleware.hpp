#pragma once

#include <mock_server/middleware/move_fault.hpp>

#include <drogon/HttpMiddleware.h>

#include <mutex>
#include <vector>

namespace pretahovana::mock_server {

// Consume the configured steps once, in incoming move-request order.
class MoveFaultMiddleware final : public drogon::HttpMiddleware<MoveFaultMiddleware, false> {
public:
    explicit MoveFaultMiddleware(std::vector<MoveFault> steps) : steps_(std::move(steps)) {}
    void invoke(const drogon::HttpRequestPtr& req, drogon::MiddlewareNextCallback&& next,
                drogon::MiddlewareCallback&& reply) override;

private:
    MoveFault next_step();
    const std::vector<MoveFault> steps_;
    std::mutex mutex_;
    std::size_t cursor_ = 0;
};

} // namespace pretahovana::mock_server
