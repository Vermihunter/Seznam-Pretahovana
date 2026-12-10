#include <http/transport.hpp>

#include <gtest/gtest.h>
#include <cstdlib>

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
    EXPECT_THROW(pretahovana::http::get("file:///dev/null"), std::runtime_error);
}

} // namespace
