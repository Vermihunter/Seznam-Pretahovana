#include <config/mcts_config.hpp>

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <limits>

namespace pretahovana {

TEST(MctsConfigTest, ProjectConfigProvidesAUsableSimulationBudget) {
    const auto options = load_mcts_options();
    const auto budget = options.budget_for({});
    const auto now = std::chrono::steady_clock::time_point{};
    EXPECT_TRUE(budget.can_start_simulation(0, 0, now));
    EXPECT_FALSE(budget.can_start_simulation(options.simulation_limit, 0, now));
}

class MctsConfigFileTest : public ::testing::Test {
protected:
    std::filesystem::path path;
    nlohmann::json config{{"uct_exploration", 0.25},
                          {"simulation_limit", 8},
                          {"seed", 7},
                          {"rollout", "uniform_random"}};

    void save() const {
        std::ofstream(path) << config;
    }
    void SetUp() override {
        auto directory =
            (std::filesystem::temp_directory_path() / "pretahovana-mcts-XXXXXX").string();
        ASSERT_NE(mkdtemp(directory.data()), nullptr);
        path = std::filesystem::path(directory) / "mcts.json";
    }

    void TearDown() override {
        if (!path.empty()) {
            std::filesystem::remove(path);
            std::filesystem::remove(path.parent_path());
        }
    }
};

TEST_F(MctsConfigFileTest, ReadsAnExplicitFileIncludingChangesBetweenLoads) {
    save();
    const auto options = load_mcts_options(path);
    EXPECT_EQ(options.uct_exploration, 0.25);
    EXPECT_EQ(options.simulation_limit, 8);
    EXPECT_EQ(options.seed, 7u);
    EXPECT_EQ(options.rollout, RolloutStrategy::uniform_random);
    EXPECT_EQ(options.endgame_empties, 0);

    config["seed"] = 0;
    config["rollout"] = "capture_gain";
    config["simulation_limit"] = 1;
    config["endgame_empties"] = 6;
    save();
    const auto edited = load_mcts_options(path);
    EXPECT_EQ(edited.seed, 0u);
    EXPECT_EQ(edited.rollout, RolloutStrategy::capture_gain);
    EXPECT_EQ(edited.simulation_limit, 1);
    EXPECT_EQ(edited.endgame_empties, 6);
}

TEST_F(MctsConfigFileTest, ReportsMissingAndMalformedFiles) {
    EXPECT_THROW(load_mcts_options(path), std::runtime_error);
    std::ofstream(path) << "{";
    EXPECT_THROW(load_mcts_options(path), std::invalid_argument);
}

TEST_F(MctsConfigFileTest, RejectsInvalidValuesWithoutTruncatingOrWrapping) {
    auto reject = [&](const char* key, nlohmann::json value) {
        const auto original = config.at(key);
        config[key] = value;
        save();
        EXPECT_THROW(load_mcts_options(path), std::invalid_argument) << key << " = " << value;
        config[key] = original;
    };
    reject("uct_exploration", -1);
    reject("uct_exploration", true);
    reject("simulation_limit", 0);
    reject("simulation_limit", 2.5);
    reject("simulation_limit", std::numeric_limits<std::uint64_t>::max());
    reject("seed", -1);
    reject("seed", 4294967296ULL);
    reject("rollout", "unknown");
    config["endgame_empties"] = 4;
    reject("endgame_empties", -1);
    reject("endgame_empties", 2.5);
    config.erase("seed");
    save();
    EXPECT_THROW(load_mcts_options(path), std::invalid_argument);
}

} // namespace pretahovana
