#include <http/client.hpp>

#include <gtest/gtest.h>
#include <cstdlib>
#include <future>
#include <type_traits>

namespace {

TEST(HttpTransportTest, ReadsResponseBodiesAndHttpErrorsOverLoopback) {
    const char* url = std::getenv("TEST_MOCK_URL");
    ASSERT_NE(url, nullptr);
    const std::string origin(url);

    const auto health = pretahovana::http::get(origin + "/health");
    EXPECT_EQ(health.status, 200);
    EXPECT_NE(health.body.find("\"ok\""), std::string::npos);

    const auto protected_route = pretahovana::http::get(origin + "/me");
    EXPECT_EQ(protected_route.status, 401);
    EXPECT_NE(protected_route.body.find("unauthorized"), std::string::npos);
}

TEST(HttpTransportTest, ReportsUnsupportedProtocolsAsTransferFailures) {
    EXPECT_THROW(pretahovana::http::get("file:///dev/null"), pretahovana::http::TransportError);
}

using namespace std::chrono_literals;
using pretahovana::http::Transport;
static_assert(!std::is_copy_constructible_v<Transport>);

TEST(HttpConnectionTest, ReusesAConnectionWithinEachWorker) {
    const char* url = std::getenv("TEST_CONNECTION_URL");
    ASSERT_NE(url, nullptr);
    const auto connection = pretahovana::http::get(url).body;
    ASSERT_FALSE(connection.empty());
    EXPECT_EQ(pretahovana::http::get(url).body, connection);
    auto worker = std::async(std::launch::async, [url] {
        return pretahovana::http::get(url).body;
    });
    EXPECT_NE(worker.get(), connection);
}

TEST(HttpConnectionTest, TotalTimeoutAbortsAStalledResponseAndAllowsAnotherRequest) {
    const char* url = std::getenv("TEST_CONNECTION_URL");
    ASSERT_NE(url, nullptr);
    const auto timeouts = pretahovana::http::client_timeouts();
    EXPECT_EQ(timeouts.connect, 850ms); // From .env.client.local.
    EXPECT_EQ(timeouts.total, 200ms);   // Exported setting overrides the file.
    Transport client;
    EXPECT_THROW(client.get(std::string(url) + "/stall"), pretahovana::http::RequestTimeout);
    EXPECT_EQ(client.get(url).status, 200);
}

TEST(HttpConnectionTest, RejectsAnUntrustedHttpsCertificate) {
    const char* url = std::getenv("TEST_UNTRUSTED_URL");
    ASSERT_NE(url, nullptr);
    EXPECT_THROW(Transport{}.get(url), std::runtime_error);
}

TEST(HttpConnectionTest, AuthenticatedPostThenPublicGetResetsHeadersAndMethod) {
    using pretahovana::http::Access;
    pretahovana::http::Client client;
    const auto posted = client.post("/inspect", Access::authenticated, R"({"level":1})");
    EXPECT_EQ(posted.body, R"(POST|authenticated|application/json|{"level":1})");
    EXPECT_EQ(client.get("/inspect", Access::public_route).body, "GET|public||");
    EXPECT_EQ(client.post("/inspect", Access::authenticated).body, "POST|authenticated||");
}

TEST(HttpConnectionTest, DoesNotReplayMoveAfterDroppedReply) {
    using namespace pretahovana::http;
    Client client;
    EXPECT_EQ(client.get("/dropped-moves", Access::public_route).body, "0");
    EXPECT_THROW(client.submit_move("drop-test", 2, 4), TransportError);
    EXPECT_EQ(client.get("/dropped-moves", Access::public_route).body, "1");
}

TEST(HttpConnectionTest, DoesNotReplayMatchCreationAfterDroppedReply) {
    using namespace pretahovana::http;
    Client client;
    EXPECT_EQ(client.get("/dropped-matches", Access::public_route).body, "0");
    EXPECT_THROW(client.create_match(), TransportError);
    EXPECT_EQ(client.get("/dropped-matches", Access::public_route).body, "1");
}

TEST(HttpConnectionTest, KeepsCredentialsOnTheConfiguredOrigin) {
    using pretahovana::http::Access;
    pretahovana::http::Client client;
    EXPECT_EQ(client.get("/redirect", Access::authenticated).status, 307);
    EXPECT_EQ(client.get("/redirect-count", Access::public_route).body, "0");
    EXPECT_THROW(client.get("https://elsewhere.test/me", Access::authenticated), std::invalid_argument);
    EXPECT_THROW(client.get("//elsewhere.test/me", Access::authenticated), std::invalid_argument);

    auto config = pretahovana::http::client_config();
    config.token.clear();
    pretahovana::http::Client guest(config);
    EXPECT_EQ(guest.get("/inspect", Access::public_route).status, 200);
    EXPECT_THROW(guest.get("/inspect", Access::authenticated), std::invalid_argument);
}

TEST(HttpConnectionTest, RejectsUnboundedTimeouts) {
    EXPECT_THROW((Transport({0ms, 1s})), std::invalid_argument);
    EXPECT_THROW((Transport({1s, -1ms})), std::invalid_argument);
}

} // namespace
