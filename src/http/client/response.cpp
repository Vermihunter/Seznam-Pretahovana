#include <http/client/response.hpp>

namespace pretahovana::http {

HttpError::HttpError(long status, std::optional<protocol::Error> details)
    : std::runtime_error("HTTP " + std::to_string(status) +
                         (details ? ": " + details->message : "")),
      status(status), details(std::move(details)) {}

ProtocolError::ProtocolError(long status, const char* reason)
    : std::runtime_error("Invalid response for HTTP " + std::to_string(status) + ": " + reason),
      status(status) {}

void Response::throw_http_error() const {
    // Proxies can return HTML and interrupted services can return incomplete JSON.
    // In either case the original HTTP status remains meaningful.
    std::optional<protocol::Error> details;
    try {
        details = nlohmann::json::parse(body).get<protocol::Error>();
        if (details->game)
            details->game->received_at = received_at;
    } catch (const nlohmann::json::exception&) {
        // Missing, malformed or incorrectly typed JSON fields.
    } catch (const std::invalid_argument&) {
        // A protocol field failed semantic validation.
    }
    throw HttpError(status, std::move(details));
}

} // namespace pretahovana::http
