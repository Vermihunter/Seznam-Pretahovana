#include <config/provider_config.hpp>
#include <llm/providers/ollama_provider.hpp>

#include <gtest/gtest.h>

namespace pretahovana::llm {
namespace {
using Json = nlohmann::json;

TEST(ProviderConfig, LocalExampleLoadsAndConstructsAnOllamaProvider) {
    const auto config = load_provider_config(LLM_EXAMPLE_CONFIG);
    EXPECT_EQ(config.provider, ProviderKind::ollama);
    EXPECT_EQ(config.endpoint, "http://127.0.0.1:11434");
    EXPECT_FALSE(config.model.name.empty());
    EXPECT_EQ(config.model.max_output_tokens, 128u);
    EXPECT_NE(dynamic_cast<OllamaProvider*>(make_provider(config).get()), nullptr);
}

TEST(ProviderConfig, ExplicitRemoteSelectionNeedsNoCredentialsUntilProviderConstruction) {
    const auto config =
        parse_provider_config({{"provider", "openai"}, {"model", "experiment-model"}});
    EXPECT_EQ(config.provider, ProviderKind::openai);
    EXPECT_EQ(config.endpoint, "https://api.openai.com");
    EXPECT_FALSE(config.model.temperature);
    EXPECT_FALSE(config.model.max_output_tokens);
    EXPECT_FALSE(config.model.reasoning_effort);
}

TEST(ProviderConfig, ReadsCustomOriginAndModelOptions) {
    const auto config = parse_provider_config({{"provider", "ollama"},
                                               {"model", "local-model"},
                                               {"endpoint", "http://localhost:9000/"},
                                               {"temperature", 0},
                                               {"top_p", 0.8},
                                               {"max_output_tokens", 64},
                                               {"think", false}});
    EXPECT_EQ(config.endpoint, "http://localhost:9000");
    EXPECT_EQ(config.model.temperature, 0);
    EXPECT_EQ(config.model.top_p, 0.8);
    EXPECT_EQ(config.model.think, false);
    EXPECT_EQ(config.model.max_output_tokens, 64u);
}

TEST(ProviderConfig, RejectsInvalidAndIncompatibleSettings) {
    const Json base = {{"provider", "openai"}, {"model", "experiment-model"}};
    for (const Json& patch : std::vector<Json>{
             {{"provider", "unknown"}},
             {{"provider", nullptr}},
             {{"model", " "}},
             {{"model", 1}},
             {{"endpoint", "http://remote.test"}},
             {{"endpoint", "https://key@remote.test"}},
             {{"max_output_tokens", 0}},
             {{"max_output_tokens", 2.5}},
             {{"max_output_tokens", 4294967296ULL}},
             {{"temperature", true}},
             {{"top_p", "1"}},
             {{"provider", "ollama"}, {"think", 1}},
             {{"temperature", -0.5}},
             {{"temperature", 2.1}},
             {{"top_p", 1.1}},
             {{"think", true}},
             {{"reasoning_effort", "typo"}},
             {{"provider", "ollama"}, {"reasoning_effort", "xhigh"}},
             {{"pricing", nullptr}},
             {{"pricing", {{"input_usd_per_million", 0}}}},
             {{"pricing", {{"input_usd_per_million", -1}, {"output_usd_per_million", 1}}}},
             {{"pricing", {{"input_usd_per_million", 1}, {"output_usd_per_million", "free"}}}},
             {{"provider", "ollama"}, {"think", false}, {"reasoning_effort", "low"}},
             {{"api_key", "private"}},
         }) {
        auto config = base;
        config.update(patch);
        EXPECT_THROW(parse_provider_config(config), std::invalid_argument) << patch.dump();
    }
    EXPECT_THROW(parse_provider_config(Json{{"model", "m"}}), std::invalid_argument);
    EXPECT_THROW(parse_provider_config(Json{{"provider", "ollama"}}), std::invalid_argument);
}

} // namespace
} // namespace pretahovana::llm
