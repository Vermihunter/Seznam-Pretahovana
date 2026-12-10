#pragma once

#include <protocol/json.hpp>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

namespace pretahovana::http {

// The transfer failed before a complete HTTP response was available.
class TransportError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// A non-success status may include the API's recovery details.
class HttpError : public std::runtime_error {
public:
    HttpError(long status, std::optional<protocol::Error> details);
    long status;
    std::optional<protocol::Error> details;
};

// The server reported success, but the body did not match the endpoint's schema.
class ProtocolError : public std::runtime_error {
public:
    ProtocolError(long status, const char* reason);
    long status;
};

struct Response {
    long status;
    std::string body;

    // Return a typed result only after both status and payload are validated.
    template<class T>
    T decode() const {
        if (status < 200 || status >= 300) throw_http_error();
        try {
            return nlohmann::json::parse(body).get<T>();
        } catch (const nlohmann::json::exception& error) {
            throw ProtocolError(status, error.what());
        } catch (const std::invalid_argument& error) {
            throw ProtocolError(status, error.what());
        }
    }

private:
    [[noreturn]] void throw_http_error() const;
};

} // namespace pretahovana::http
