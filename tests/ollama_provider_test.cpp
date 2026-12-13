#include <config/provider_config.hpp>
#include <llm/inference_budget.hpp>
#include <llm/prompt/move_response_schema.hpp>
#include <llm/providers/ollama_provider.hpp>

#include <gtest/gtest.h>

#include <cstdlib>
#include <thread>

namespace pretahovana::llm {
namespace {
using namespace std::chrono_literals;

InferenceRequest request(std::string model) {
    return {.messages = {{Role::system, "rules"}, {Role::user, "position"}},
            .response_schema = *move_response_schema(Board<HexGeometry<1>>{}),
            .model = {.name = std::move(model), .temperature = 0.25, .max_output_tokens = 20}};
}

class OllamaTest : public ::testing::Test {
protected:
    OllamaProvider provider{std::getenv("OLLAMA_FIXTURE_URL")};
};

TEST_F(OllamaTest, UsesConfiguredEndpointModelAndGenerationSettings) {
    for (const std::string option : {"effort", "boolean"}) {
        nlohmann::json settings = {
            {"provider", "ollama"},    {"endpoint", std::getenv("OLLAMA_FIXTURE_URL")},
            {"model", option},         {"temperature", 0.25},
            {"max_output_tokens", 20}, {"top_p", 0.9}};
        if (option == "effort")
            settings["reasoning_effort"] = "medium";
        else
            settings["think"] = false;
        const auto config = parse_provider_config(settings);
        auto turn = request(option);
        turn.model = config.model;
        EXPECT_TRUE(
            std::holds_alternative<std::string>(make_provider(config)->infer(turn).outcome));
    }
}

TEST_F(OllamaTest, ReturnsAssistantContentAndOptionalMetrics) {
    const auto result = provider.infer(request("success"));
    ASSERT_TRUE(std::holds_alternative<std::string>(result.outcome));
    EXPECT_EQ(std::get<std::string>(result.outcome), R"({"move":3})");
    EXPECT_EQ(result.latency, 123ms);
    EXPECT_EQ(result.timings.load, 12ns);
    EXPECT_EQ(result.timings.prompt_evaluation, 34ns);
    EXPECT_EQ(result.timings.generation, 56ns);
    ASSERT_TRUE(result.usage);
    EXPECT_EQ(result.usage->input_tokens, 12);
    EXPECT_EQ(result.usage->output_tokens, 4);

    const auto minimal = provider.infer(request("minimal"));
    EXPECT_TRUE(std::holds_alternative<std::string>(minimal.outcome));
    EXPECT_FALSE(minimal.usage);
    EXPECT_FALSE(minimal.latency);
}

TEST_F(OllamaTest, PropagatesFailuresAndTheirReasons) {
    for (const auto& [model, code] : {std::pair{"dropped", ProviderErrorCode::unavailable},
                                      {"http", ProviderErrorCode::http_error},
                                      {"model-error", ProviderErrorCode::model_error},
                                      {"invalid-json", ProviderErrorCode::invalid_response},
                                      {"incomplete", ProviderErrorCode::invalid_response},
                                      {"wrong-role", ProviderErrorCode::invalid_response},
                                      {"oversize-duration", ProviderErrorCode::invalid_response},
                                      {"bad-metrics", ProviderErrorCode::invalid_response}}) {
        SCOPED_TRACE(model);
        auto result = provider.infer(request(model));
        ASSERT_TRUE(std::holds_alternative<ProviderError>(result.outcome));
        const auto& error = std::get<ProviderError>(result.outcome);
        EXPECT_EQ(error.code, code);
        EXPECT_FALSE(error.message.empty());
        if (error.code == ProviderErrorCode::http_error) {
            EXPECT_NE(error.message.find("404"), std::string::npos);
            EXPECT_NE(error.message.find("model missing"), std::string::npos);
        }
        if (error.code == ProviderErrorCode::model_error) {
            EXPECT_EQ(error.message, "load failed");
        }
    }
}

TEST_F(OllamaTest, HonoursDeadlineAndCancellationDuringTransfer) {
    const auto start = std::chrono::steady_clock::now();
    const auto timed =
        InferenceBudget({}, 200ms, start).infer(provider, [] { return request("deadline"); });
    EXPECT_EQ(std::get<ProviderError>(timed.outcome).code, ProviderErrorCode::deadline_exceeded);
    EXPECT_LT(std::chrono::steady_clock::now() - start, 2s);
    std::stop_source stop;
    std::jthread canceller([&] {
        std::this_thread::sleep_for(200ms);
        stop.request_stop();
    });
    const auto before = std::chrono::steady_clock::now();
    auto cancelled = provider.infer(request("cancel"), stop.get_token());
    EXPECT_EQ(std::get<ProviderError>(cancelled.outcome).code, ProviderErrorCode::cancelled);
    EXPECT_LT(std::chrono::steady_clock::now() - before, 3s);

    EXPECT_TRUE(
        std::holds_alternative<std::string>(provider.infer(request("after-cancel")).outcome));
}
} // namespace
} // namespace pretahovana::llm
