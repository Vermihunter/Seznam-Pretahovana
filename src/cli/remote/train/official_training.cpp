#include "build_revision.hpp"
#include <cli/remote/train/official_training.hpp>

#include <curl/curl.h>

#include <cerrno>
#include <memory>
#include <strings.h>
#include <sys/wait.h>
#include <unistd.h>

namespace pretahovana::train {
namespace {

bool is_official_server(const std::string& origin) {
    std::unique_ptr<CURLU, decltype(&curl_url_cleanup)> url(curl_url(), curl_url_cleanup);
    char* host = nullptr;
    if (!url || curl_url_set(url.get(), CURLUPART_URL, origin.c_str(), 0) != CURLUE_OK ||
        curl_url_get(url.get(), CURLUPART_HOST, &host, 0) != CURLUE_OK) {
        throw std::invalid_argument("Invalid training server URL");
    }
    const bool official = strcasecmp(host, "pretahovana.prcek.io") == 0 ||
                          strcasecmp(host, "pretahovana.prcek.io.") == 0;
    curl_free(host);
    return official;
}

bool checkout_matches_build() {
    if (build_revision[0] == '\0')
        return false;
    const auto pid = fork();
    if (pid == 0) {
        execlp("bash", "bash", check_script, source_dir, build_revision, nullptr);
        _exit(127);
    }
    if (pid < 0)
        throw std::runtime_error("Could not start Git revision check");
    int status;
    while (waitpid(pid, &status, 0) < 0) {
        if (errno != EINTR)
            throw std::runtime_error("Could not read Git revision check");
    }
    return WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

} // namespace

void prepare_official_training(http::ClientConfig& client) {
    if (!is_official_server(client.base_url))
        return;
    if (!checkout_matches_build()) {
        throw std::runtime_error("Official training requires a clean checkout matching the build. "
                                 "Commit your changes and rebuild train.");
    }
    const std::string revision(build_revision);
    const auto hash_start = revision.find('_') + 1;
    client.log_directory /= revision.substr(0, hash_start + 12);
    client.log_commit = revision.substr(hash_start);
}

} // namespace pretahovana::train
