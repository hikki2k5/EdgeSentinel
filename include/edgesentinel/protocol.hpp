#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <variant>

namespace edgesentinel {

enum class RequestPriority { normal, high };

struct TelemetryRequest final {
    std::string request_id;
    std::string device_id;
    std::uint64_t sequence{};
    std::array<double, 256> samples{};
    RequestPriority priority{RequestPriority::normal};
};

struct StatusRequest final {
    std::string request_id;
};

using ProtocolRequest = std::variant<TelemetryRequest, StatusRequest>;

struct ParseResult final {
    std::optional<ProtocolRequest> request;
    std::string request_id;
    std::string error;
};

struct ThresholdResult final {
    double rms{};
    double peak{};
    std::string decision;
};

[[nodiscard]] ParseResult parse_request(std::string_view payload);
[[nodiscard]] ThresholdResult evaluate_threshold(const TelemetryRequest& request,
                                                 double warning_peak);
[[nodiscard]] std::string make_result_response(const TelemetryRequest& request,
                                               const ThresholdResult& result);
[[nodiscard]] std::string make_status_response(std::string_view request_id,
                                               std::size_t active_clients, std::uint64_t received,
                                               std::uint64_t invalid);
[[nodiscard]] std::string make_error_response(std::string_view request_id, std::string_view status,
                                              std::string_view message);
[[nodiscard]] std::string frame_payload(std::string_view payload);

} // namespace edgesentinel
