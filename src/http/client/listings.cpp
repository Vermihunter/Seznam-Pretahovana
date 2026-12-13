#include <http/client/client.hpp>
#include <protocol/json/listings.hpp>

namespace pretahovana::http {
namespace {
std::string encode_cursor(const std::string& cursor) {
    constexpr char hex[] = "0123456789ABCDEF";
    std::string encoded;
    for (unsigned char c : cursor) {
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
            c == '-' || c == '_' || c == '.' || c == '~') {
            encoded += c;
        } else {
            encoded += '%';
            encoded += hex[c >> 4];
            encoded += hex[c & 15];
        }
    }
    return encoded;
}
} // namespace

protocol::GamePage Client::games(int limit, std::optional<std::string> before,
                                 std::optional<int> level, std::optional<std::string> status) {
    if (limit < 1 || limit > 100)
        throw std::invalid_argument("Page size must be 1 through 100");
    std::string path = "/games?limit=" + std::to_string(limit);
    if (level) {
        if (*level < 1 || *level > 14)
            throw std::invalid_argument("Invalid game level filter");
        path += "&level=" + std::to_string(*level);
    }
    if (status) {
        if (*status != "playing" && *status != "finished")
            throw std::invalid_argument("Invalid status filter");
        path += "&status=" + *status;
    }
    if (before)
        path += "&before=" + encode_cursor(*before);
    return get(path, Access::authenticated).decode<protocol::GamePage>();
}

protocol::MatchList Client::matches() {
    return get("/matches", Access::authenticated).decode<protocol::MatchList>();
}
} // namespace pretahovana::http
