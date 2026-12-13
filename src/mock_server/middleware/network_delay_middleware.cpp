#include <mock_server/middleware/network_delay_middleware.hpp>

#include <trantor/net/EventLoop.h>

namespace pretahovana::mock_server {
namespace {

void after(trantor::EventLoop& loop, std::chrono::milliseconds delay,
           std::function<void()> resume) {
    if (delay.count() == 0) {
        resume();
    } else {
        loop.runAfter(delay, std::move(resume));
    }
}

} // namespace

void NetworkDelayMiddleware::invoke(const drogon::HttpRequestPtr&,
                                    drogon::MiddlewareNextCallback&& next,
                                    drogon::MiddlewareCallback&& reply) {
    if (!sampler_.enabled()) {
        next(std::move(reply));
        return;
    }

    auto* loop = trantor::EventLoop::getEventLoopOfCurrentThread();
    const auto delays = sampler_.next();
    auto send = [loop, delay = delays.outbound,
                 reply = std::move(reply)](const drogon::HttpResponsePtr& response) {
        after(*loop, delay, [reply, response] { reply(response); });
    };
    after(*loop, delays.inbound,
          [next = std::move(next), send = std::move(send)]() mutable { next(std::move(send)); });
}

} // namespace pretahovana::mock_server
