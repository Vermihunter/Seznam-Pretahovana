#include <http/client/client.hpp>

#include <algorithm>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace pretahovana::http {
namespace {

bool has_control(std::string_view text) {
    return std::any_of(text.begin(), text.end(),
                       [](unsigned char ch) { return ch < 0x20 || ch == 0x7f; });
}

} // namespace

void validate_origin(std::string& url) {
    const std::string_view text(url);
    if (!text.starts_with("https://") && !text.starts_with("http://")) {
        throw std::invalid_argument("Expected an HTTP or HTTPS origin");
    }
    auto authority = text.substr(text.find("://") + 3);
    if (authority.ends_with('/'))
        authority.remove_suffix(1);
    if (authority.empty() || authority.find_first_of("/@?#\\ ") != authority.npos ||
        has_control(authority)) {
        throw std::invalid_argument("Origin must contain only a scheme, host and optional port");
    }
    if (url.ends_with('/'))
        url.pop_back();
}

Client::Client(ClientConfig config) : config_(std::move(config)), transport_(config_.timeouts) {
    validate_origin(config_.base_url);
    if (config_.submit_reserve.count() < 0)
        throw std::invalid_argument("Negative submission reserve");
    if (has_control(config_.token) || config_.token.find(' ') != std::string::npos) {
        throw std::invalid_argument("CLIENT_TOKEN contains invalid characters");
    }
    if (config_.user_agent.empty() || has_control(config_.user_agent)) {
        throw std::invalid_argument("Invalid CLIENT_USER_AGENT");
    }
}

std::string Client::resource_path(const char* collection, const std::string& id) {
    if (id.empty() || id == "." || id == ".." ||
        id.find_first_not_of(
            "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-._~") != id.npos) {
        throw std::invalid_argument("Expected a URL-safe resource ID");
    }
    return std::string(collection) + "/" + id;
}

Response Client::get(const std::string& path, Access access) {
    return request(path, access, false, nullptr);
}

Response Client::post(const std::string& path, Access access,
                      const std::optional<std::string>& json, RequestControl control) {
    return request(path, access, true, json ? &*json : nullptr, control);
}

Response Client::request(const std::string& path, Access access, bool post, const std::string* json,
                         RequestControl control) {
    if (!path.starts_with('/') || path.starts_with("//") || has_control(path) ||
        path.find_first_of("\\# ") != std::string::npos) {
        throw std::invalid_argument("Expected a path on the configured origin");
    }
    const bool authenticated = access == Access::authenticated;
    if (authenticated && config_.token.empty()) {
        throw std::invalid_argument("CLIENT_TOKEN is required for authenticated requests");
    }
    return transport_.perform(config_.base_url + path, post, json, &config_, authenticated,
                              control);
}

} // namespace pretahovana::http
