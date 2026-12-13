#pragma once

#include <http/client/client.hpp>
#include <llm/provider.hpp>

namespace pretahovana::llm {

// One provider per worker. The request supplies the Ollama model name and generation options.
class OllamaProvider final : public Provider {
public:
    explicit OllamaProvider(std::string base_url, http::Timeouts timeouts = {});

private:
    InferenceResult perform_inference(const InferenceRequest& request,
                                      std::stop_token stop) override;
    http::Client client_;
};

} // namespace pretahovana::llm
