#pragma once

#include <mock_server/middleware/network_delay.hpp>

#include <drogon/HttpMiddleware.h>

namespace pretahovana::mock_server {

class NetworkDelayMiddleware final : public drogon::HttpMiddleware<NetworkDelayMiddleware, false> {
public:
    explicit NetworkDelayMiddleware(NetworkDelayConfig config) : sampler_(config) {}

    void invoke(const drogon::HttpRequestPtr&, drogon::MiddlewareNextCallback&& next,
                drogon::MiddlewareCallback&& reply) override;

private:
    NetworkDelaySampler sampler_;
};

} // namespace pretahovana::mock_server
