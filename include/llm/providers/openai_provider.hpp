#pragma once

#include <http/client/client.hpp>
#include <llm/provider.hpp>

namespace pretahovana::llm {

// Uses OPENAI_API_KEY and an HTTPS origin. A custom CA bundle can trust a private endpoint.
// Successful replies carry raw assistant text for MoveResponseValidator at the caller boundary.
class OpenAIProvider final : public Provider {
public:
    explicit OpenAIProvider(std::string origin = "https://api.openai.com",
                            http::Timeouts timeouts = {}, std::filesystem::path ca_bundle = {});

private:
    InferenceResult perform_inference(const InferenceRequest& request,
                                      std::stop_token stop) override;
    http::Client client_;
};

} // namespace pretahovana::llm
