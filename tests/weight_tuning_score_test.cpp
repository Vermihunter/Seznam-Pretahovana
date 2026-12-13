#include "../benchmarks/common/evaluation_match.hpp"

#include <gtest/gtest.h>

namespace pretahovana::benchmark {

TEST(WeightTuningScoreTest, DeductsOneBoardPerCandidateTimeoutAcrossBothSeats) {
    TournamentStatistics stats{};
    stats.a.as_first = {.stones = 28, .timeouts = 1};
    stats.a.as_second = {.stones = 25, .timeouts = 1};
    stats.b.as_first = {.stones = 26, .timeouts = 1};
    stats.b.as_second = {.stones = 27};

    EXPECT_DOUBLE_EQ(mean_margin(stats, 2), 0.0);
    EXPECT_DOUBLE_EQ(mean_margin(stats, 2, board_size), -18.5);
}

} // namespace pretahovana::benchmark
