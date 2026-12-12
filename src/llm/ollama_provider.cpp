#include <llm/ollama_provider.hpp>

namespace pretahovana::llm {
namespace {
using Json = nlohmann::json;

std::string_view role_name(Role role) {
    switch (role) {
        case Role::system: return "system";
        case Role::user: return "user";
        case Role::assistant: return "assistant";
    }
    throw std::invalid_argument("Unknown chat role");
}

std::string chat_body(const InferenceRequest& request) {
    if (request.model.name.empty()) throw std::invalid_argument("Ollama requires a model name");
    if (!request.response_schema.is_object()) throw std::invalid_argument("Ollama requires a JSON object schema");
    auto messages = Json::array();
    for (const auto& message : request.messages) {
        messages.push_back({{"role", role_name(message.role)}, {"content", message.content}});
    }
    Json body = {{"model", request.model.name}, {"messages", std::move(messages)},
                 {"stream", false}, {"format", request.response_schema}};
    if (request.model.temperature) body["options"]["temperature"] = *request.model.temperature;
    if (request.model.max_output_tokens) body["options"]["num_predict"] = *request.model.max_output_tokens;
    return body.dump();
}

InferenceResult failed(ProviderErrorCode code, std::string message) {
    return {.outcome = ProviderError{code, std::move(message)}};
}

std::optional<std::uint64_t> counter(const Json& reply, const char* field) {
    auto entry = reply.find(field);
    if (entry == reply.end()) return std::nullopt;
    if (!entry->is_number_unsigned()) throw std::invalid_argument(std::string("Invalid Ollama counter: ") + field);
    return entry->get<std::uint64_t>();
}

std::optional<std::chrono::nanoseconds> duration(const Json& reply, const char* field) {
    const auto ns = counter(reply, field);
    if (!ns) return std::nullopt;
    if (*ns > std::chrono::nanoseconds::max().count()) throw std::invalid_argument(std::string("Invalid duration: ") + field);
    return std::chrono::nanoseconds(*ns);
}

InferenceResult decode_reply(const http::Response& response) {
    const auto reply = Json::parse(response.body, nullptr, false);
    const auto error = reply.find("error");
    if (response.status < 200 || response.status >= 300) {
        auto reason = "Ollama HTTP " + std::to_string(response.status);
        if (error != reply.end() && error->is_string()) reason += ": " + error->get<std::string>();
        return failed(ProviderErrorCode::http_error, std::move(reason));
    }
    if (!reply.is_object()) return failed(ProviderErrorCode::invalid_response, "Expected an Ollama chat response");
    try {
        if (error != reply.end()) return failed(ProviderErrorCode::model_error, error->get<std::string>());
        const auto& message = reply.at("message");
        if (reply.at("done") != true || message.at("role") != "assistant") {
            return failed(ProviderErrorCode::invalid_response, "Expected a completed assistant message");
        }
        InferenceResult result{.outcome = message.at("content").get<std::string>()};
        TokenUsage usage{counter(reply, "prompt_eval_count"), counter(reply, "eval_count")};
        if (usage.input_tokens || usage.output_tokens) result.usage = usage;
        if (auto total = duration(reply, "total_duration")) {
            result.latency = std::chrono::duration_cast<std::chrono::milliseconds>(*total);
        }
        result.timings = {duration(reply, "load_duration"), duration(reply, "prompt_eval_duration"), duration(reply, "eval_duration")};
        return result;
    } catch (const Json::exception& e) {
        return failed(ProviderErrorCode::invalid_response, e.what());
    } catch (const std::invalid_argument& e) {
        return failed(ProviderErrorCode::invalid_response, e.what());
    }
}

} // namespace

OllamaProvider::OllamaProvider(std::string base_url, http::Timeouts timeouts)
    : client_(http::ClientConfig{.base_url = std::move(base_url), .timeouts = timeouts}) {}

InferenceResult OllamaProvider::perform_inference(const InferenceRequest& request, std::stop_token stop) {
    try {
        const auto response = client_.post("/api/chat", http::Access::public_route, chat_body(request),
                                           {request.deadline, stop});
        if (stop.stop_requested()) return failed(ProviderErrorCode::cancelled, "Ollama inference cancelled");
        if (std::chrono::steady_clock::now() >= request.deadline) {
            return failed(ProviderErrorCode::deadline_exceeded, "Ollama inference deadline expired");
        }
        return decode_reply(response);
    } catch (const http::RequestTimeout& e) {
        return failed(ProviderErrorCode::deadline_exceeded, e.what());
    } catch (const http::TransportError& e) {
        if (stop.stop_requested()) return failed(ProviderErrorCode::cancelled, "Ollama inference cancelled");
        return failed(ProviderErrorCode::unavailable, e.what());
    } catch (const std::invalid_argument& e) {
        return failed(ProviderErrorCode::invalid_request, e.what());
    } catch (const Json::exception& e) {
        return failed(ProviderErrorCode::invalid_request, e.what());
    }
}

} // namespace pretahovana::llm
