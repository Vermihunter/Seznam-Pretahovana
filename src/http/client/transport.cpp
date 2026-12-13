#include <http/client/client.hpp>

#include <curl/curl.h>

#include <algorithm>
#include <limits>
#include <memory>
#include <stdexcept>
#include <utility>

namespace pretahovana::http {
namespace {

// Translate curl failures into the exceptions used by request recovery.
void check(CURLcode result) {
    if (result == CURLE_OPERATION_TIMEDOUT) {
        throw RequestTimeout(curl_easy_strerror(result));
    }
    if (result != CURLE_OK) {
        throw TransportError(curl_easy_strerror(result));
    }
}

// A lost response on a reused connection can make libcurl replay a POST.
int allow_first_attempt(void* context, char*, char*, int, int) noexcept {
    auto& started = *static_cast<bool*>(context);
    if (started) {
        return CURL_PREREQFUNC_ABORT;
    }
    started = true;
    return CURL_PREREQFUNC_OK;
}

// Stop the active transfer when its caller requests cancellation.
int check_cancellation(void* context, curl_off_t, curl_off_t, curl_off_t, curl_off_t) noexcept {
    return static_cast<std::stop_token*>(context)->stop_requested() ? 1 : 0;
}

// Own the curl header list for the duration of one request.
struct Headers {
    curl_slist* list = nullptr;
    // Keep the original list intact if curl cannot allocate another header.
    void append(const std::string& header) {
        auto* updated = curl_slist_append(list, header.c_str());
        if (!updated) {
            throw std::bad_alloc();
        }
        list = updated;
    }
    // Release the request headers after detaching them from the handle.
    ~Headers() {
        curl_slist_free_all(list);
    }
};

// Detach borrowed headers and request bodies before they go out of scope.
// Resetting the options preserves the handle's connection pool.
struct ResetOptions {
    CURL* handle;
    // Clear borrowed request settings while retaining reusable connections.
    ~ResetOptions() {
        curl_easy_reset(handle);
    }
};

// Manage process-wide curl initialization before any easy handles are used.
struct CurlRuntime {
    // Initialize curl once for all worker transports.
    CurlRuntime() {
        check(curl_global_init(CURL_GLOBAL_DEFAULT));
    }
    // Release process-wide curl resources at shutdown.
    ~CurlRuntime() {
        curl_global_cleanup();
    }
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

// Validate the millisecond count before passing it to the curl C API.
long timeout_ms(std::chrono::milliseconds duration) {
    if (duration.count() <= 0 || duration.count() > std::numeric_limits<long>::max()) {
        throw std::invalid_argument("HTTP timeouts must fit in a positive millisecond count");
    }
    return static_cast<long>(duration.count());
}

// Restrict every request to HTTP(S) and verify the peer before sending data.
void configure_protocols(CURL* curl) {
    // The running libcurl can be older than the headers used for compilation.
#if LIBCURL_VERSION_NUM >= 0x075500
    const auto protocols = curl_easy_setopt(curl, CURLOPT_PROTOCOLS_STR, "http,https");
    if (protocols != CURLE_UNKNOWN_OPTION) {
        check(protocols);
    } else
#endif
    {
        check(curl_easy_setopt(curl, CURLOPT_PROTOCOLS,
                               static_cast<long>(CURLPROTO_HTTP | CURLPROTO_HTTPS)));
    }
    check(curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L));
    check(curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L));
    check(curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L));
}

// Attach only the credentials authorized for this request.
void configure_client(CURL* curl, Headers& headers, const ClientConfig& config,
                      bool authenticated) {
    if (!config.ca_bundle.empty()) {
        check(curl_easy_setopt(curl, CURLOPT_CAINFO, config.ca_bundle.c_str()));
    }

    check(curl_easy_setopt(curl, CURLOPT_USERAGENT, config.user_agent.c_str()));
    headers.append("Accept: application/json");
    if (authenticated) {
        headers.append("Authorization: Bearer " + config.token);
    }
}

// Borrow the POST body for this transfer and reject a replay on a reused connection.
void configure_post(CURL* curl, Headers& headers, const std::string* json, bool& post_started) {
    check(curl_easy_setopt(curl, CURLOPT_PREREQFUNCTION, allow_first_attempt));
    check(curl_easy_setopt(curl, CURLOPT_PREREQDATA, &post_started));
    headers.append(json ? "Content-Type: application/json" : "Content-Type:");
    check(curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE_LARGE,
                           static_cast<curl_off_t>(json ? json->size() : 0)));
    check(curl_easy_setopt(curl, CURLOPT_POSTFIELDS, json ? json->c_str() : ""));
}

// Apply the caller's stop token and shorten the transfer timeout to its remaining budget.
void configure_limits(CURL* curl, RequestControl& control, long total_ms) {
    if (control.stop.stop_possible()) {
        check(curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, check_cancellation));
        check(curl_easy_setopt(curl, CURLOPT_XFERINFODATA, &control.stop));
        check(curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L));
    }

    auto timeout = std::chrono::milliseconds(total_ms);
    const auto now = std::chrono::steady_clock::now();
    if (control.deadline <= now) {
        throw RequestTimeout("Request deadline expired");
    }
    if (control.deadline != std::chrono::steady_clock::time_point::max()) {
        timeout = std::min(
            timeout, std::chrono::duration_cast<std::chrono::milliseconds>(control.deadline - now));
        if (timeout.count() == 0) {
            throw RequestTimeout("Request deadline expired");
        }
    }
    check(curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS, timeout_ms(timeout)));
}

} // namespace

// Each worker owns a connection pool and its response buffer.
struct Transport::State {
    // Keep the write callback's buffer alive through handle cleanup.
    long connect_ms;
    long total_ms;
    std::string body;
    std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> handle{curl_easy_init(), curl_easy_cleanup};
};

// Use the configured default connection and transfer timeouts.
Transport::Transport() : Transport(client_timeouts()) {}

// Allocate an independent handle and validate its configured limits.
Transport::Transport(Timeouts timeouts) {
    static const CurlRuntime runtime;
    state_ = std::make_unique<State>();
    auto* curl = state_->handle.get();
    if (!curl) {
        throw std::runtime_error("Could not allocate a libcurl easy handle");
    }

    state_->connect_ms = timeout_ms(timeouts.connect);
    state_->total_ms = timeout_ms(timeouts.total);
}

// Release the worker's handle and its pooled connections.
Transport::~Transport() = default;

// Fetch an arbitrary HTTP(S) URL without client credentials.
Response Transport::get(const std::string& url) {
    return perform(url, false, nullptr, nullptr, false);
}

// Configure and execute one transfer using the worker's reusable handle.
Response Transport::perform(const std::string& url, bool post, const std::string* json,
                            const ClientConfig* config, bool authenticated,
                            RequestControl control) {
    state_->body.clear();
    auto* curl = state_->handle.get();
    Headers headers;
    bool post_started = false;
    // Declare the guard last so callbacks and headers are detached before their storage expires.
    ResetOptions reset{curl};
    configure_protocols(curl);
    check(curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT_MS, state_->connect_ms));

    check(curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, append_body));
    check(curl_easy_setopt(curl, CURLOPT_WRITEDATA, &state_->body));
    check(curl_easy_setopt(curl, CURLOPT_URL, url.c_str()));
    check(curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 0L));

    if (config) {
        configure_client(curl, headers, *config, authenticated);
    }
    if (post) {
        configure_post(curl, headers, json, post_started);
    }

    // All storage borrowed by libcurl remains alive until the options guard resets the handle.
    check(curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers.list));
    configure_limits(curl, control, state_->total_ms);
    check(curl_easy_perform(curl));
    long status = 0;
    check(curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status));
    return {status, std::move(state_->body)};
}

// Reuse one default transport per calling thread.
Response get(const std::string& url) {
    thread_local Transport transport;
    return transport.get(url);
}

} // namespace pretahovana::http
