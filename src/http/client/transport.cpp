#include <http/client/client.hpp>

#include <curl/curl.h>
#include <algorithm>
#include <limits>
#include <memory>
#include <utility>
#include <stdexcept>

namespace pretahovana::http {
namespace {

void check(CURLcode result) {
    if (result == CURLE_OPERATION_TIMEDOUT) throw RequestTimeout(curl_easy_strerror(result));
    if (result != CURLE_OK) {
        throw TransportError(curl_easy_strerror(result));
    }
}

// A lost response on a reused connection can make libcurl replay a POST.
int allow_first_attempt(void* context, char*, char*, int, int) noexcept {
    auto& started = *static_cast<bool*>(context);
    if (started) return CURL_PREREQFUNC_ABORT;
    started = true;
    return CURL_PREREQFUNC_OK;
}

int check_cancellation(void* context, curl_off_t, curl_off_t, curl_off_t, curl_off_t) noexcept {
    return static_cast<std::stop_token*>(context)->stop_requested() ? 1 : 0;
}

struct Headers {
    curl_slist* list = nullptr;
    void append(const std::string& header) {
        auto* updated = curl_slist_append(list, header.c_str());
        if (!updated) throw std::bad_alloc();
        list = updated;
    }
    ~Headers() { curl_slist_free_all(list); }
};

// Detach borrowed headers and request bodies before they go out of scope.
// Resetting the options preserves the handle's connection pool.
struct ResetOptions {
    CURL* handle;
    ~ResetOptions() { curl_easy_reset(handle); }
};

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

long timeout_ms(std::chrono::milliseconds duration) {
    if (duration.count() <= 0 || duration.count() > std::numeric_limits<long>::max()) {
        throw std::invalid_argument("HTTP timeouts must fit in a positive millisecond count");
    }
    return static_cast<long>(duration.count());
}

} // namespace

struct Transport::State {
    // Keep the write callback's buffer alive through handle cleanup.
    long connect_ms;
    long total_ms;
    std::string body;
    std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> handle{curl_easy_init(), curl_easy_cleanup};
};

Transport::Transport() : Transport(client_timeouts()) {}

Transport::Transport(Timeouts timeouts) {
    static const CurlRuntime runtime;
    state_ = std::make_unique<State>();
    auto* curl = state_->handle.get();
    if (!curl) throw std::runtime_error("Could not allocate a libcurl easy handle");

    state_->connect_ms = timeout_ms(timeouts.connect);
    state_->total_ms = timeout_ms(timeouts.total);
}

Transport::~Transport() = default;

Response Transport::get(const std::string& url) {
    return perform(url, false, nullptr, nullptr, false);
}

Response Transport::perform(const std::string& url, bool post, const std::string* json,
                            const ClientConfig* config, bool authenticated, RequestControl control) {
    state_->body.clear();
    auto* curl = state_->handle.get();
    Headers headers;
    bool post_started = false;
    ResetOptions reset{curl};
    // The running libcurl can be older than the headers used for compilation.
#if LIBCURL_VERSION_NUM >= 0x075500
    const auto protocols = curl_easy_setopt(curl, CURLOPT_PROTOCOLS_STR, "http,https");
    if (protocols != CURLE_UNKNOWN_OPTION) {
        check(protocols);
    } else
#endif
    {
        check(curl_easy_setopt(curl, CURLOPT_PROTOCOLS, static_cast<long>(CURLPROTO_HTTP | CURLPROTO_HTTPS)));
    }
    check(curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L));
    check(curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L));
    check(curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L));
    check(curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT_MS, state_->connect_ms));

    check(curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, append_body));
    check(curl_easy_setopt(curl, CURLOPT_WRITEDATA, &state_->body));
    check(curl_easy_setopt(curl, CURLOPT_URL, url.c_str()));
    check(curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 0L));
    if (config) {
        if (!config->ca_bundle.empty()) check(curl_easy_setopt(curl, CURLOPT_CAINFO, config->ca_bundle.c_str()));
        check(curl_easy_setopt(curl, CURLOPT_USERAGENT, config->user_agent.c_str()));
        headers.append("Accept: application/json");
        if (authenticated) headers.append("Authorization: Bearer " + config->token);
    }
    if (post) {
        check(curl_easy_setopt(curl, CURLOPT_PREREQFUNCTION, allow_first_attempt));
        check(curl_easy_setopt(curl, CURLOPT_PREREQDATA, &post_started));
        headers.append(json ? "Content-Type: application/json" : "Content-Type:");
        check(curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE_LARGE, static_cast<curl_off_t>(json ? json->size() : 0)));
        check(curl_easy_setopt(curl, CURLOPT_POSTFIELDS, json ? json->c_str() : ""));
    }
    check(curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers.list));
    if (control.stop.stop_possible()) {
        check(curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, check_cancellation));
        check(curl_easy_setopt(curl, CURLOPT_XFERINFODATA, &control.stop));
        check(curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L));
    }
    auto timeout = std::chrono::milliseconds(state_->total_ms);
    const auto now = std::chrono::steady_clock::now();
    if (control.deadline <= now) throw RequestTimeout("Request deadline expired");
    if (control.deadline != std::chrono::steady_clock::time_point::max()) {
        timeout = std::min(timeout, std::chrono::duration_cast<std::chrono::milliseconds>(control.deadline - now));
        if (timeout.count() == 0) throw RequestTimeout("Request deadline expired");
    }
    check(curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS, timeout_ms(timeout)));
    check(curl_easy_perform(curl));
    long status = 0;
    check(curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status));
    return {status, std::move(state_->body)};
}

Response get(const std::string& url) {
    thread_local Transport transport;
    return transport.get(url);
}

} // namespace pretahovana::http
