#include "prompt_messages.hpp"
#include <llm/providers/ollama_provider.hpp>

#include <chrono>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

namespace pretahovana::llm {
namespace {
using Json = nlohmann::json;

std::string chat_body(const InferenceRequest& request) {
    request.model.validate(ProviderKind::ollama);
    if (!request.response_schema.is_object())
        throw std::invalid_argument("Ollama requires a JSON object schema");
    Json body = {{"model", request.model.name},
                 {"messages", detail::prompt_messages(request.messages)},
                 {"stream", false},
                 {"format", request.response_schema}};
    if (request.model.temperature)
        body["options"]["temperature"] = *request.model.temperature;
    if (request.model.max_output_tokens)
        body["options"]["num_predict"] = *request.model.max_output_tokens;
    if (request.model.top_p)
        body["options"]["top_p"] = *request.model.top_p;
    if (request.model.think)
        body["think"] = *request.model.think;
    if (request.model.reasoning_effort)
        body["think"] = *request.model.reasoning_effort;
    return body.dump();
}

InferenceResult failed(ProviderErrorCode code, std::string message) {
    return {.outcome = ProviderError{code, std::move(message)}};
}

std::optional<std::uint64_t> counter(const Json& reply, const char* field) {
    auto entry = reply.find(field);
    if (entry == reply.end() || entry->is_null())
        return std::nullopt;
    if (!entry->is_number_unsigned())
        throw std::invalid_argument(std::string("Invalid Ollama counter: ") + field);
    return entry->get<std::uint64_t>();
}

// Reject counters that cannot be represented by the signed duration type.
std::optional<std::chrono::nanoseconds> duration(const Json& reply, const char* field) {
    const auto ns = counter(reply, field);
    if (!ns) {
        return std::nullopt;
    }

    using Nanoseconds = std::chrono::nanoseconds;
    if (!std::in_range<Nanoseconds::rep>(*ns)) {
        throw std::invalid_argument(std::string("Invalid duration: ") + field);
    }
    return Nanoseconds{static_cast<Nanoseconds::rep>(*ns)};
}

InferenceResult decode_reply(const http::Response& response) {
    const auto reply = Json::parse(response.body, nullptr, false);
    const auto error = reply.find("error");
    if (response.status < 200 || response.status >= 300) {
        auto reason = "Ollama HTTP " + std::to_string(response.status);
        if (error != reply.end() && error->is_string())
            reason += ": " + error->get<std::string>();
        return failed(ProviderErrorCode::http_error, std::move(reason));
    }
    if (!reply.is_object())
        return failed(ProviderErrorCode::invalid_response, "Expected an Ollama chat response");
    InferenceResult result;
    try {
        TokenUsage usage{counter(reply, "prompt_eval_count"), counter(reply, "eval_count")};
        if (usage.input_tokens || usage.output_tokens)
            result.usage = usage;
        if (auto total = duration(reply, "total_duration")) {
            result.latency = std::chrono::duration_cast<std::chrono::milliseconds>(*total);
        }
        result.timings = {duration(reply, "load_duration"), duration(reply, "prompt_eval_duration"),
                          duration(reply, "eval_duration")};
        if (error != reply.end())
            result.outcome =
                ProviderError{ProviderErrorCode::model_error, error->get<std::string>()};
        else if (reply.at("done") != true || reply.at("message").at("role") != "assistant") {
            result.outcome = ProviderError{ProviderErrorCode::invalid_response,
                                           "Expected a completed assistant message"};
        } else {
            result.outcome = reply.at("message").at("content").get<std::string>();
        }
    } catch (const Json::exception& e) {
        result.outcome = ProviderError{ProviderErrorCode::invalid_response, e.what()};
    } catch (const std::invalid_argument& e) {
        result.outcome = ProviderError{ProviderErrorCode::invalid_response, e.what()};
    }
    return result;
}

} // namespace

OllamaProvider::OllamaProvider(std::string base_url, http::Timeouts timeouts)
    : client_(http::ClientConfig{.base_url = std::move(base_url), .timeouts = timeouts}) {}

InferenceResult OllamaProvider::perform_inference(const InferenceRequest& request,
                                                  std::stop_token stop) {
    try {
        const auto response = client_.post("/api/chat", http::Access::public_route,
                                           chat_body(request), {request.deadline, stop});
        if (auto error = inference_interruption(request.deadline, stop)) {
            return {.outcome = std::move(*error)};
        }
        return decode_reply(response);
    } catch (const http::RequestTimeout& e) {
        return failed(ProviderErrorCode::deadline_exceeded, e.what());
    } catch (const http::TransportError& e) {
        return failed(ProviderErrorCode::unavailable, e.what());
    } catch (const std::invalid_argument& e) {
        return failed(ProviderErrorCode::invalid_request, e.what());
    } catch (const Json::exception& e) {
        return failed(ProviderErrorCode::invalid_request, e.what());
    }
}

} // namespace pretahovana::llm
