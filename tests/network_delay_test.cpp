#include <mock_server/middleware/network_delay.hpp>

#include <gtest/gtest.h>

#include <set>

namespace pretahovana::mock_server {
namespace {

using namespace std::chrono_literals;

TEST(NetworkDelayTest, DisabledByDefaultAndFixedDelaysAreIndependent) {
    NetworkDelaySampler disabled({});
    EXPECT_FALSE(disabled.enabled());
    const auto none = disabled.next();
    EXPECT_EQ(none.inbound, 0ms);
    EXPECT_EQ(none.outbound, 0ms);

    NetworkDelaySampler fixed({.request = 3ms, .response = 20ms});
    const auto delays = fixed.next();
    EXPECT_EQ(delays.inbound, 3ms);
    EXPECT_EQ(delays.outbound, 20ms);
}

TEST(NetworkDelayTest, SeedReplaysJitterAndSpikesOnBothLegs) {
    NetworkDelayConfig config{.request = 5ms,
                              .response = 11ms,
                              .jitter = 4ms,
                              .spike = 100ms,
                              .spike_percent = 25,
                              .seed = 42};
    NetworkDelaySampler first(config);
    NetworkDelaySampler replay(config);
    std::set<std::chrono::milliseconds> offsets;
    for (int i = 0; i < 100; ++i) {
        const auto sample = first.next();
        const auto again = replay.next();
        EXPECT_EQ(sample.inbound, again.inbound);
        EXPECT_EQ(sample.outbound, again.outbound);
        for (auto offset : {sample.inbound - config.request, sample.outbound - config.response}) {
            EXPECT_TRUE((offset >= 0ms && offset <= 4ms) || (offset >= 100ms && offset <= 104ms));
            offsets.insert(offset);
        }
    }
    EXPECT_LT(*offsets.begin(), config.spike);
    EXPECT_GE(*offsets.rbegin(), config.spike);
    EXPECT_GT(offsets.size(), 2u);
}

} // namespace
} // namespace pretahovana::mock_server
