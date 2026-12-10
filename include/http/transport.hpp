#pragma once

#include <string>

namespace pretahovana::http {

struct Response {
    long status;
    std::string body;
};

// Fetch an HTTP(S) URL. HTTP errors retain their status and body;
// transfer failures throw std::runtime_error.
Response get(const std::string& url);

} // namespace pretahovana::http
