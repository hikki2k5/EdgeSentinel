#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <variant>

namespace edgesentinel {

inline constexpr std::size_t dsp_display_points = 64U;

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
    std::array<double, dsp_display_points> waveform{};
    std::array<double, dsp_display_points> spectrum{};
};

struct StatusSnapshot final {
    std::size_t active_clients{};
    std::size_t queue_depth{};
    std::size_t queue_capacity{};
    std::size_t queue_high_water{};
    std::size_t workers{};
    std::uint64_t received{};
    std::uint64_t invalid{};
    std::uint64_t admitted{};
    std::uint64_t completed{};
    std::uint64_t errors{};
    std::uint64_t busy{};
    std::uint64_t expired{};
    std::uint64_t orphaned{};
    std::uint64_t average_latency_us{};
    std::string equipment{"UNKNOWN"};
    std::optional<double> rms;
    std::optional<double> peak;
    std::array<double, dsp_display_points> waveform{};
    std::array<double, dsp_display_points> spectrum{};
};

[[nodiscard]] ParseResult parse_request(std::string_view payload);
[[nodiscard]] ThresholdResult evaluate_threshold(const TelemetryRequest& request,
                                                 double warning_peak);
[[nodiscard]] std::string make_result_response(const TelemetryRequest& request,
                                               const ThresholdResult& result);
[[nodiscard]] std::string make_status_response(std::string_view request_id,
                                               const StatusSnapshot& snapshot);
[[nodiscard]] std::string make_error_response(std::string_view request_id, std::string_view status,
                                              std::string_view message);
[[nodiscard]] std::string frame_payload(std::string_view payload);

} // namespace edgesentinel
