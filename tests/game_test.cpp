#include <core/game/game.hpp>

#include <gtest/gtest.h>

TEST(GameTest, ReportsGameName) {
    EXPECT_EQ(pretahovana::game_name(), "Přetahovaná");
}
