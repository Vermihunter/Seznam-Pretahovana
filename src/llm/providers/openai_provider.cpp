#include "prompt_messages.hpp"
#include <llm/providers/openai_provider.hpp>

#include <cstdlib>

namespace pretahovana::llm {
namespace {
using Json = nlohmann::json;

http::ClientConfig connection(std::string origin, http::Timeouts timeouts,
                              std::filesystem::path ca_bundle) {
    if (!origin.starts_with("https://"))
        throw std::invalid_argument("OpenAI requires an HTTPS origin");
    const char* key = std::getenv("OPENAI_API_KEY");
    if (!key || !*key)
        throw std::invalid_argument("OPENAI_API_KEY is required");
    return {.base_url = std::move(origin),
            .token = key,
            .timeouts = timeouts,
            .ca_bundle = std::move(ca_bundle)};
}

std::string request_body(const InferenceRequest& request) {
    request.model.validate(ProviderKind::openai);
    if (!request.response_schema.is_object())
        throw std::invalid_argument("OpenAI requires a JSON object schema");
    Json format = {{"type", "json_schema"},
                   {"name", "move"},
                   {"strict", true},
                   {"schema", request.response_schema}};
    Json body = {{"model", request.model.name},
                 {"input", detail::prompt_messages(request.messages)},
                 {"text", {{"format", std::move(format)}}},
                 {"store", false}};
    if (request.model.temperature)
        body["temperature"] = *request.model.temperature;
    if (request.model.max_output_tokens)
        body["max_output_tokens"] = *request.model.max_output_tokens;
    if (request.model.top_p)
        body["top_p"] = *request.model.top_p;
    if (request.model.reasoning_effort)
        body["reasoning"] = {{"effort", *request.model.reasoning_effort}};
    return body.dump();
}

using Outcome = decltype(InferenceResult::outcome);

Outcome assistant_output(const Json& reply) {
    const auto& status = reply.at("status");
    if (status == "incomplete") {
        std::string message = "OpenAI response incomplete";
        const auto details = reply.find("incomplete_details");
        if (details != reply.end() && details->is_object()) {
            const auto reason = details->value("reason", std::string{});
            if (reason == "max_output_tokens" || reason == "content_filter")
                message += ": " + reason;
        }
        return ProviderError{ProviderErrorCode::incomplete, std::move(message)};
    }
    if (status == "failed")
        return ProviderError{ProviderErrorCode::model_error, "OpenAI response failed"};
    if (status != "completed" || !reply.at("output").is_array()) {
        return ProviderError{ProviderErrorCode::invalid_response,
                             "Expected completed OpenAI output"};
    }

    std::string text;
    for (const auto& item : reply.at("output")) {
        if (item.at("type") != "message")
            continue; // For example, reasoning before the final answer.
        if (item.at("role") != "assistant" || item.at("status") != "completed" ||
            !item.at("content").is_array()) {
            return ProviderError{ProviderErrorCode::invalid_response,
                                 "Expected a completed assistant message"};
        }
        if (item.value("phase", Json(nullptr)) == "commentary")
            continue;
        for (const auto& part : item.at("content")) {
            if (part.at("type") == "refusal")
                return ProviderError{ProviderErrorCode::refused, "OpenAI refused the request"};
            if (part.at("type") != "output_text") {
                return ProviderError{ProviderErrorCode::invalid_response,
                                     "Unexpected assistant content"};
            }
            text += part.at("text").get_ref<const std::string&>();
        }
    }
    if (text.empty())
        return ProviderError{ProviderErrorCode::invalid_response, "Missing assistant text"};
    return text;
}

std::optional<std::uint64_t> token_count(const Json& usage, const char* field) {
    const auto count = usage.find(field);
    if (count == usage.end() || count->is_null())
        return std::nullopt;
    if (!count->is_number_unsigned())
        throw std::invalid_argument("Invalid OpenAI token usage");
    return count->get<std::uint64_t>();
}

InferenceResult decode_reply(const http::Response& response) {
    // Upstream errors may echo part of an API key. Keep diagnostics local.
    if (response.status == 400) {
        const auto body = Json::parse(response.body, nullptr, false);
        const auto error = body.find("error");
        if (error != body.end() && error->is_object()) {
            const auto param = error->find("param");
            for (const auto* setting :
                 {"temperature", "top_p", "max_output_tokens", "reasoning", "reasoning.effort"}) {
                if (param != error->end() && *param == setting) {
                    return {.outcome = ProviderError{ProviderErrorCode::invalid_request,
                                                     std::string("OpenAI rejected ") + setting +
                                                         " for the selected model"}};
                }
            }
        }
    }
    if (response.status < 200 || response.status >= 300) {
        return {.outcome = ProviderError{ProviderErrorCode::http_error,
                                         "OpenAI HTTP " + std::to_string(response.status)}};
    }
    InferenceResult result;
    try {
        const auto reply = Json::parse(response.body);
        auto usage = reply.find("usage");
        if (usage != reply.end() && !usage->is_null()) {
            if (!usage->is_object())
                throw std::invalid_argument("Invalid OpenAI token usage");
            result.usage = TokenUsage{token_count(*usage, "input_tokens"),
                                      token_count(*usage, "output_tokens")};
        }
        result.outcome = assistant_output(reply);
    } catch (const Json::exception&) {
        result.outcome =
            ProviderError{ProviderErrorCode::invalid_response, "Malformed OpenAI response"};
    } catch (const std::invalid_argument&) {
        result.outcome =
            ProviderError{ProviderErrorCode::invalid_response, "Invalid OpenAI token usage"};
    }
    return result;
}

} // namespace

OpenAIProvider::OpenAIProvider(std::string origin, http::Timeouts timeouts,
                               std::filesystem::path ca_bundle)
    : client_(connection(std::move(origin), timeouts, std::move(ca_bundle))) {}

InferenceResult OpenAIProvider::perform_inference(const InferenceRequest& request,
                                                  std::stop_token stop) {
    try {
        const auto response = client_.post("/v1/responses", http::Access::authenticated,
                                           request_body(request), {request.deadline, stop});
        if (auto error = inference_interruption(request.deadline, stop)) {
            return {.outcome = std::move(*error)};
        }
        return decode_reply(response);
    } catch (const http::RequestTimeout& e) {
        return {.outcome = ProviderError{ProviderErrorCode::deadline_exceeded, e.what()}};
    } catch (const http::TransportError& e) {
        return {.outcome = ProviderError{ProviderErrorCode::unavailable, e.what()}};
    } catch (const std::invalid_argument& e) {
        return {.outcome = ProviderError{ProviderErrorCode::invalid_request, e.what()}};
    } catch (const Json::exception&) {
        return {.outcome = ProviderError{ProviderErrorCode::invalid_request,
                                         "Invalid OpenAI request data"}};
    }
}

} // namespace pretahovana::llm
