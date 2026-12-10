#pragma once

#include <http/timeouts.hpp>
#include <memory>
#include <string>

namespace pretahovana::http {

struct ClientConfig;

struct Response {
    long status;
    std::string body;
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
                     const ClientConfig* config, bool authenticated);
    struct State;
    std::unique_ptr<State> state_;
};

// Convenience API using the calling thread's transport and default timeouts.
Response get(const std::string& url);

} // namespace pretahovana::http
