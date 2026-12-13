#include <tournament/reporting/llm_report.hpp>

#include <nlohmann/json.hpp>

#include <cmath>
#include <limits>

namespace pretahovana {
namespace {
using Json = nlohmann::json;
using namespace llm;

const char* name(ProviderErrorCode error) {
    switch (error) {
    case ProviderErrorCode::cancelled:
        return "cancelled";
    case ProviderErrorCode::deadline_exceeded:
        return "deadline_exceeded";
    case ProviderErrorCode::invalid_request:
        return "invalid_request";
    case ProviderErrorCode::unavailable:
        return "unavailable";
    case ProviderErrorCode::http_error:
        return "http_error";
    case ProviderErrorCode::model_error:
        return "model_error";
    case ProviderErrorCode::refused:
        return "refused";
    case ProviderErrorCode::incomplete:
        return "incomplete";
    case ProviderErrorCode::invalid_response:
        return "invalid_response";
    }
    return "unknown";
}

const char* name(MoveResponseError error) {
    switch (error) {
    case MoveResponseError::stale_position:
        return "stale_position";
    case MoveResponseError::invalid_json:
        return "invalid_json";
    case MoveResponseError::invalid_format:
        return "invalid_format";
    case MoveResponseError::illegal_move:
        return "illegal_move";
    }
    return "unknown";
}

const char* name(SearchLimitReason) {
    return "node_limit";
}

template <class T>
Json nullable(const std::optional<T>& value) {
    return value ? Json(*value) : Json(nullptr);
}

double milliseconds(std::chrono::steady_clock::duration duration) {
    return std::chrono::duration<double, std::milli>(duration).count();
}

std::optional<double> estimated_cost(const TokenUsage& usage,
                                     const std::optional<TokenPricing>& pricing) {
    if (!pricing || (!usage.input_tokens && pricing->input_usd_per_million != 0) ||
        (!usage.output_tokens && pricing->output_usd_per_million != 0))
        return std::nullopt;
    const double input = (usage.input_tokens.value_or(0) / 1e6) * pricing->input_usd_per_million;
    const double output = (usage.output_tokens.value_or(0) / 1e6) * pricing->output_usd_per_million;
    if (!std::isfinite(input + output))
        return std::nullopt;
    return input + output;
}

void add_tokens(std::optional<std::uint64_t>& total, std::optional<std::uint64_t> count) {
    if (!total || !count || *count > std::numeric_limits<std::uint64_t>::max() - *total)
        total.reset();
    else
        *total += *count;
}
} // namespace

void LlmStatistics::record(const llm::MoveDecision& decision, bool timed_out) {
    if (!timed_out) {
        model_moves += decision.source() == MoveSource::model;
        fallback_moves += decision.source() == MoveSource::fallback;
    }
    const auto& reason = decision.fallback_reason;
    const auto& req = decision.request;
    deadlines += timed_out || reason == FallbackReason{ProviderErrorCode::deadline_exceeded} ||
                 (req && req->error == ProviderErrorCode::deadline_exceeded);
    invalid_responses += (reason && std::holds_alternative<MoveResponseError>(*reason)) ||
                         (req && req->error == ProviderErrorCode::invalid_response);
    if (!req)
        return;
    ++requests;
    provider_errors += req->error.has_value();
    total_latency += req->latency;
    add_tokens(usage.input_tokens, req->usage.input_tokens);
    add_tokens(usage.output_tokens, req->usage.output_tokens);
}

Json llm_settings_report(const TournamentLlmConfig& config) {
    const auto& model = config.model;
    Json settings{{"provider", config.provider},
                  {"model", model.name},
                  {"endpoint", config.endpoint},
                  {"budget_ms", config.budget.count()},
                  {"prompt_version", config.prompt_version},
                  {"temperature", nullable(model.temperature)},
                  {"top_p", nullable(model.top_p)},
                  {"max_output_tokens", nullable(model.max_output_tokens)},
                  {"think", nullable(model.think)},
                  {"reasoning_effort", nullable(model.reasoning_effort)},
                  {"pricing", nullptr}};
    if (config.pricing)
        settings["pricing"] = {{"input_usd_per_million", config.pricing->input_usd_per_million},
                               {"output_usd_per_million", config.pricing->output_usd_per_million}};
    return settings;
}

Json llm_move_report(const MoveDecision& decision, const std::optional<TokenPricing>& pricing) {
    const auto& req = decision.request;
    const auto usage = req ? req->usage : TokenUsage{0, 0};
    Json source = nullptr;
    if (decision.source() == MoveSource::model)
        source = "model";
    if (decision.source() == MoveSource::fallback)
        source = "fallback";
    Json report{{"source", source},
                {"fallback_reason", nullptr},
                {"request_attempted", req.has_value()},
                {"provider_error", nullptr},
                {"request_latency_ms", nullptr},
                {"provider_latency_ms", nullptr},
                {"input_tokens", nullable(usage.input_tokens)},
                {"output_tokens", nullable(usage.output_tokens)},
                {"estimated_cost_usd", nullable(estimated_cost(usage, pricing))}};
    if (decision.fallback_reason) {
        report["fallback_reason"] =
            std::visit([](auto reason) { return name(reason); }, *decision.fallback_reason);
    }
    if (req) {
        report["request_latency_ms"] = milliseconds(req->latency);
        if (req->error)
            report["provider_error"] = name(*req->error);
        if (req->provider_latency)
            report["provider_latency_ms"] = req->provider_latency->count();
        if (req->timings.load)
            report["load_ms"] = milliseconds(*req->timings.load);
        if (req->timings.prompt_evaluation)
            report["prompt_eval_ms"] = milliseconds(*req->timings.prompt_evaluation);
        if (req->timings.generation)
            report["generation_ms"] = milliseconds(*req->timings.generation);
    }
    return report;
}

Json llm_statistics_report(const LlmStatistics& s, const std::optional<TokenPricing>& pricing) {
    return {{"model_moves", s.model_moves},
            {"fallback_moves", s.fallback_moves},
            {"model_move_fraction",
             s.moves() ? Json(double(s.model_moves) / s.moves()) : Json(nullptr)},
            {"invalid_responses", s.invalid_responses},
            {"deadlines", s.deadlines},
            {"provider_errors", s.provider_errors},
            {"requests", s.requests},
            {"mean_request_latency_ms",
             s.requests ? Json(milliseconds(s.total_latency) / s.requests) : Json(nullptr)},
            {"input_tokens", nullable(s.usage.input_tokens)},
            {"output_tokens", nullable(s.usage.output_tokens)},
            {"estimated_cost_usd", nullable(estimated_cost(s.usage, pricing))}};
}

} // namespace pretahovana
