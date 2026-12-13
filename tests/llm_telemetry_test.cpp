#include <llm/llm_player.hpp>
#include <tournament/reporting/tournament_export.hpp>

#include <gtest/gtest.h>

#include <thread>

namespace pretahovana {
namespace {
using namespace std::chrono_literals;

TEST(LlmTelemetry, AGameTimeoutRetainsUsageWithoutCountingTheUnplayedMove) {
    class LateProvider final : public llm::Provider {
        llm::InferenceResult perform_inference(const llm::InferenceRequest& request,
                                               std::stop_token) override {
            std::this_thread::sleep_until(request.deadline + 5ms);
            return {.outcome = std::string{R"({"move":3})"}, .usage = llm::TokenUsage{10, 2}};
        }
    };
    using Geometry = HexGeometry<1>;
    llm::LLMPlayer<Geometry> player(std::make_unique<LateProvider>(), {.name = "late"}, 2s);
    GreedyPlayer<Geometry> opponent;
    const auto game = run_game<Geometry>(player, opponent, {}, Side::first, 100ms);
    ASSERT_EQ(game.timed_out_by, Side::first);
    ASSERT_TRUE(game.history.empty());
    ASSERT_TRUE(game.timeout_llm);

    TournamentConfig config{42, {"llm"}, {"greedy"}};
    config.a.llm = TournamentLlmConfig{"fixture", {.name = "late"}, "http://localhost",
                                       2s,        "rules-v1",       llm::TokenPricing{1, 2}};
    const auto report = nlohmann::json::parse(export_tournament<Geometry>(config, {game}));
    const auto& stats = report.at("statistics").at("a").at("llm");
    EXPECT_EQ(stats.at("requests"), 1);
    EXPECT_EQ(stats.at("deadlines"), 1);
    EXPECT_EQ(stats.at("model_moves"), 0);
    EXPECT_EQ(stats.at("fallback_moves"), 0);
    EXPECT_TRUE(stats.at("model_move_fraction").is_null());
    EXPECT_DOUBLE_EQ(stats.at("estimated_cost_usd").get<double>(), 0.000014);
    EXPECT_EQ(report.at("games")[0].at("timeout_llm").at("provider_error"), "deadline_exceeded");
}

TEST(LlmTelemetry, KeepsPartialUsageSeparateFromKnownZero) {
    llm::MoveDecision decision{.move = Move{2},
                               .request = llm::RequestMetrics{1ms, {std::nullopt, 0}}};
    LlmStatistics stats;
    stats.record(decision);
    const auto priced = llm_statistics_report(stats, llm::TokenPricing{1, 2});
    EXPECT_TRUE(priced.at("input_tokens").is_null());
    EXPECT_EQ(priced.at("output_tokens"), 0);
    EXPECT_TRUE(priced.at("estimated_cost_usd").is_null());
    const auto free = llm_statistics_report(stats, llm::TokenPricing{0, 0});
    EXPECT_EQ(free.at("estimated_cost_usd"), 0);
}
} // namespace
} // namespace pretahovana
