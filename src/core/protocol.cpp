#include "edgesentinel/protocol.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <set>
#include <string>

namespace edgesentinel {
namespace {

using Json = nlohmann::json;

[[nodiscard]] bool is_safe_identifier(std::string_view value) {
    if (value.empty() || value.size() > 64U) {
        return false;
    }
    return std::all_of(value.begin(), value.end(), [](unsigned char character) {
        return (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z') ||
               (character >= '0' && character <= '9') || character == '-' || character == '_' ||
               character == '.' || character == ':';
    });
}

[[nodiscard]] std::string safe_request_id(const Json& document) {
    const auto iterator = document.find("request_id");
    if (iterator == document.end() || !iterator->is_string()) {
        return {};
    }
    const auto value = iterator->get<std::string>();
    return is_safe_identifier(value) ? value : std::string{};
}

[[nodiscard]] bool has_exact_keys(const Json& document,
                                  const std::set<std::string, std::less<>>& keys) {
    if (document.size() != keys.size()) {
        return false;
    }
    for (auto iterator = document.begin(); iterator != document.end(); ++iterator) {
        if (!keys.contains(iterator.key())) {
            return false;
        }
    }
    return true;
}

} // namespace

ParseResult parse_request(std::string_view payload) {
    ParseResult result;
    try {
        const Json document = Json::parse(payload.begin(), payload.end());
        if (!document.is_object()) {
            result.error = "request must be a JSON object";
            return result;
        }
        result.request_id = safe_request_id(document);
        if (!document.contains("version") || !document["version"].is_number_integer() ||
            document["version"].get<int>() != 1 || !document.contains("type") ||
            !document["type"].is_string()) {
            result.error = "unsupported or missing version/type";
            return result;
        }

        const std::string type = document["type"].get<std::string>();
        if (type == "status") {
            static const std::set<std::string, std::less<>> keys{"request_id", "type", "version"};
            if (!has_exact_keys(document, keys) || result.request_id.empty()) {
                result.error = "invalid status schema";
                return result;
            }
            result.request = StatusRequest{result.request_id};
            return result;
        }

        if (type != "telemetry") {
            result.error = "unknown request type";
            return result;
        }
        static const std::set<std::string, std::less<>> keys{
            "device_id", "priority", "request_id", "sample_rate_hz",
            "samples",   "sequence", "type",       "version"};
        if (!has_exact_keys(document, keys) || result.request_id.empty() ||
            !document["device_id"].is_string() || !document["sequence"].is_number_unsigned() ||
            !document["sample_rate_hz"].is_number_integer() ||
            document["sample_rate_hz"].get<int>() != 1024 || !document["priority"].is_string() ||
            !document["samples"].is_array() || document["samples"].size() != 256U) {
            result.error = "invalid telemetry schema";
            return result;
        }

        TelemetryRequest request;
        request.request_id = result.request_id;
        request.device_id = document["device_id"].get<std::string>();
        if (!is_safe_identifier(request.device_id)) {
            result.error = "invalid device_id";
            return result;
        }
        request.sequence = document["sequence"].get<std::uint64_t>();
        const std::string priority = document["priority"].get<std::string>();
        if (priority == "normal") {
            request.priority = RequestPriority::normal;
        } else if (priority == "high") {
            request.priority = RequestPriority::high;
        } else {
            result.error = "invalid priority";
            return result;
        }

        for (std::size_t index = 0; index < request.samples.size(); ++index) {
            const auto& sample = document["samples"][index];
            if (!sample.is_number()) {
                result.error = "samples must be numeric";
                return result;
            }
            const double value = sample.get<double>();
            if (!std::isfinite(value)) {
                result.error = "samples must be finite";
                return result;
            }
            request.samples[index] = value;
        }
        result.request = std::move(request);
        return result;
    } catch (const Json::exception&) {
        result.error = "invalid JSON";
        return result;
    }
}

ThresholdResult evaluate_threshold(const TelemetryRequest& request, double warning_peak) {
    double peak = 0.0;
    for (const double sample : request.samples) {
        peak = std::max(peak, std::abs(sample));
    }
    double normalized_sum_squares = 0.0;
    if (peak > 0.0) {
        for (const double sample : request.samples) {
            const double normalized = sample / peak;
            normalized_sum_squares += normalized * normalized;
        }
    }
    const double rms =
        peak * std::sqrt(normalized_sum_squares / static_cast<double>(request.samples.size()));
    ThresholdResult result;
    result.rms = rms;
    result.peak = peak;
    result.decision = peak >= warning_peak ? "WARNING" : "NORMAL";
    return result;
}

std::string make_result_response(const TelemetryRequest& request, const ThresholdResult& result) {
    return Json{{"version", 1},
                {"type", "result"},
                {"request_id", request.request_id},
                {"status", "OK"},
                {"decision", result.decision},
                {"score", result.peak},
                {"rms", result.rms},
                {"peak", result.peak},
                {"backend_version", "threshold-v1"}}
        .dump();
}

std::string make_status_response(std::string_view request_id, const StatusSnapshot& snapshot) {
    Json response{{"version", 1},
                  {"type", "status"},
                  {"request_id", request_id},
                  {"status", "OK"},
                  {"daemon_state", "READY"},
                  {"active_clients", snapshot.active_clients},
                  {"queue_depth", snapshot.queue_depth},
                  {"queue_capacity", snapshot.queue_capacity},
                  {"queue_high_water", snapshot.queue_high_water},
                  {"workers", snapshot.workers},
                  {"received", snapshot.received},
                  {"invalid", snapshot.invalid},
                  {"admitted", snapshot.admitted},
                  {"completed", snapshot.completed},
                  {"errors", snapshot.errors},
                  {"busy", snapshot.busy},
                  {"expired", snapshot.expired},
                  {"orphaned", snapshot.orphaned},
                  {"average_latency_us", snapshot.average_latency_us},
                  {"equipment", snapshot.equipment},
                  {"rms", nullptr},
                  {"peak", nullptr},
                  {"waveform", snapshot.waveform},
                  {"spectrum", snapshot.spectrum}};
    if (snapshot.rms.has_value()) {
        response["rms"] = *snapshot.rms;
    }
    if (snapshot.peak.has_value()) {
        response["peak"] = *snapshot.peak;
    }
    return response.dump();
}

std::string make_error_response(std::string_view request_id, std::string_view status,
                                std::string_view message) {
    return Json{{"version", 1},      {"type", "result"},      {"request_id", request_id},
                {"status", status},  {"decision", "UNKNOWN"}, {"score", nullptr},
                {"message", message}}
        .dump();
}

std::string frame_payload(std::string_view payload) {
    if (payload.empty() || payload.size() > std::numeric_limits<std::uint32_t>::max()) {
        return {};
    }
    const auto length = static_cast<std::uint32_t>(payload.size());
    std::string framed(4U, '\0');
    framed[0] = static_cast<char>((length >> 24U) & 0xFFU);
    framed[1] = static_cast<char>((length >> 16U) & 0xFFU);
    framed[2] = static_cast<char>((length >> 8U) & 0xFFU);
    framed[3] = static_cast<char>(length & 0xFFU);
    framed.append(payload);
    return framed;
}

} // namespace edgesentinel
