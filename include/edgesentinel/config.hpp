#pragma once

#include <cstdint>
#include <filesystem>
#include <istream>
#include <stdexcept>
#include <string>

namespace edgesentinel {

struct ServiceConfig final {
    std::string bind_address{"127.0.0.1"};
    std::uint16_t port{9000};
    std::uint32_t max_clients{128};
    std::uint32_t worker_threads{4};
    std::uint32_t max_frame_bytes{64U * 1024U};
    std::uint32_t max_input_bytes{128U * 1024U};
    std::uint32_t max_output_bytes{128U * 1024U};
    std::uint32_t max_pending_jobs{256U};
    std::uint32_t max_outstanding_per_client{8U};
    std::uint32_t request_deadline_ms{100U};
    std::uint32_t processing_delay_ms{0U};
    std::uint32_t heartbeat_interval_ms{500U};
    std::uint32_t heartbeat_timeout_ms{2000U};
    std::uint32_t shutdown_grace_ms{2000U};
    std::uint32_t max_restarts{5U};
    std::uint32_t restart_window_ms{60000U};
    std::uint32_t restart_backoff_ms{500U};
    double warning_peak{1.0};
};

class ConfigError final : public std::runtime_error {
  public:
    using std::runtime_error::runtime_error;
};

[[nodiscard]] ServiceConfig parse_config(std::istream& input);
[[nodiscard]] ServiceConfig load_config(const std::filesystem::path& path);

} // namespace edgesentinel
