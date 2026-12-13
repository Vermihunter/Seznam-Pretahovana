#pragma once

#include <http/client/response.hpp>
#include <http/client/timeouts.hpp>

#include <chrono>
#include <memory>
#include <stop_token>
#include <string>

namespace pretahovana::http {

struct ClientConfig;

// Per-request limits, in addition to the configured connection and transfer timeouts.
struct RequestControl {
    std::chrono::steady_clock::time_point deadline = std::chrono::steady_clock::time_point::max();
    std::stop_token stop;
};

// Own one transport per worker. Issue requests sequentially on that worker.
class Transport {
public:
    Transport();
    explicit Transport(Timeouts timeouts);
    ~Transport();

    Response get(const std::string& url);

private:
    friend class Client;
    Response perform(const std::string& url, bool post, const std::string* json,
                     const ClientConfig* config, bool authenticated, RequestControl control = {});
    struct State;
    std::unique_ptr<State> state_;
};

// Convenience API using the calling thread's transport and default timeouts.
Response get(const std::string& url);

} // namespace pretahovana::http
