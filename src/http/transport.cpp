#include <http/transport.hpp>

#include <curl/curl.h>
#include <memory>
#include <stdexcept>

namespace pretahovana::http {
namespace {

void check(CURLcode result) {
    if (result != CURLE_OK) {
        throw std::runtime_error(curl_easy_strerror(result));
    }
}

struct CurlRuntime {
    CurlRuntime() { check(curl_global_init(CURL_GLOBAL_DEFAULT)); }
    ~CurlRuntime() { curl_global_cleanup(); }
};

// libcurl calls this with size == 1. Returning a short count aborts the transfer.
std::size_t append_body(char* data, std::size_t size, std::size_t count, void* context) noexcept {
    const auto bytes = size * count;
    auto& body = *static_cast<std::string*>(context);
    try {
        body.append(data, bytes);
        return bytes;
    } catch (...) {
        return 0;
    }
}

} // namespace

Response get(const std::string& url) {
    static const CurlRuntime runtime;
    Response response{};
    std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> handle(curl_easy_init(), curl_easy_cleanup);
    if (!handle) throw std::runtime_error("Could not allocate a libcurl easy handle");

    auto* curl = handle.get();
    check(curl_easy_setopt(curl, CURLOPT_URL, url.c_str()));
#if LIBCURL_VERSION_NUM >= 0x075500
    check(curl_easy_setopt(curl, CURLOPT_PROTOCOLS_STR, "http,https"));
#else
    check(curl_easy_setopt(curl, CURLOPT_PROTOCOLS, static_cast<long>(CURLPROTO_HTTP | CURLPROTO_HTTPS)));
#endif
    check(curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L));
    check(curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, append_body));
    check(curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response.body));
    check(curl_easy_perform(curl));
    check(curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &response.status));
    return response;
}

} // namespace pretahovana::http
