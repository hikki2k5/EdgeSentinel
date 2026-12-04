#include "edgesentinel/config.hpp"

#include <charconv>
#include <cmath>
#include <fstream>
#include <set>
#include <sstream>
#include <string_view>

namespace edgesentinel {
namespace {

[[nodiscard]] std::string_view trim(std::string_view value) {
    const auto first = value.find_first_not_of(" \t\r\n");
    if (first == std::string_view::npos) {
        return {};
    }
    const auto last = value.find_last_not_of(" \t\r\n");
    return value.substr(first, last - first + 1);
}

[[nodiscard]] std::uint32_t parse_unsigned(std::string_view value, std::string_view key,
                                           std::uint32_t minimum, std::uint32_t maximum) {
    std::uint32_t parsed = 0;
    const auto [end, error] = std::from_chars(value.data(), value.data() + value.size(), parsed);
    if (error != std::errc{} || end != value.data() + value.size() || parsed < minimum ||
        parsed > maximum) {
        throw ConfigError("invalid value for " + std::string(key));
    }
    return parsed;
}

[[nodiscard]] double parse_positive_double(std::string_view value, std::string_view key) {
    double parsed = 0.0;
    const auto [end, error] = std::from_chars(value.data(), value.data() + value.size(), parsed);
    if (error != std::errc{} || end != value.data() + value.size() || !std::isfinite(parsed) ||
        parsed <= 0.0) {
        throw ConfigError("invalid value for " + std::string(key));
    }
    return parsed;
}

} // namespace

ServiceConfig parse_config(std::istream& input) {
    constexpr std::size_t max_config_bytes = 16U * 1024U;
    std::string serialized(max_config_bytes + 1U, '\0');
    input.read(serialized.data(), static_cast<std::streamsize>(serialized.size()));
    const auto bytes_read = static_cast<std::size_t>(input.gcount());
    if (input.bad()) {
        throw ConfigError("I/O error while reading configuration");
    }
    if (bytes_read > max_config_bytes) {
        throw ConfigError("configuration exceeds 16 KiB limit");
    }
    serialized.resize(bytes_read);
    std::istringstream lines(serialized);

    ServiceConfig config;
    std::set<std::string> seen_keys;
    std::string line;
    std::size_t line_number = 0;

    while (std::getline(lines, line)) {
        ++line_number;
        const auto content = trim(line);
        if (content.empty() || content.front() == '#') {
            continue;
        }

        const auto separator = content.find('=');
        if (separator == std::string_view::npos) {
            throw ConfigError("expected key=value on line " + std::to_string(line_number));
        }
        const auto key = trim(content.substr(0, separator));
        const auto value = trim(content.substr(separator + 1));
        if (key.empty() || value.empty()) {
            throw ConfigError("empty key or value on line " + std::to_string(line_number));
        }
        if (!seen_keys.emplace(key).second) {
            throw ConfigError("duplicate key: " + std::string(key));
        }

        if (key == "bind_address") {
            if (value != "127.0.0.1") {
                throw ConfigError("bind_address must be 127.0.0.1 in the bootstrap profile");
            }
            config.bind_address = value;
        } else if (key == "port") {
            config.port = static_cast<std::uint16_t>(parse_unsigned(value, key, 1, 65535));
        } else if (key == "max_clients") {
            config.max_clients = parse_unsigned(value, key, 1, 4096);
        } else if (key == "worker_threads") {
            config.worker_threads = parse_unsigned(value, key, 1, 256);
        } else if (key == "max_frame_bytes") {
            config.max_frame_bytes = parse_unsigned(value, key, 1, 1024U * 1024U);
        } else if (key == "max_input_bytes") {
            config.max_input_bytes = parse_unsigned(value, key, 4, 2U * 1024U * 1024U);
        } else if (key == "max_output_bytes") {
            config.max_output_bytes = parse_unsigned(value, key, 4, 2U * 1024U * 1024U);
        } else if (key == "max_pending_jobs") {
            config.max_pending_jobs = parse_unsigned(value, key, 1, 65536U);
        } else if (key == "max_outstanding_per_client") {
            config.max_outstanding_per_client = parse_unsigned(value, key, 1, 1024U);
        } else if (key == "request_deadline_ms") {
            config.request_deadline_ms = parse_unsigned(value, key, 1, 60000U);
        } else if (key == "processing_delay_ms") {
            config.processing_delay_ms = parse_unsigned(value, key, 0, 1000U);
        } else if (key == "heartbeat_interval_ms") {
            config.heartbeat_interval_ms = parse_unsigned(value, key, 10, 60000U);
        } else if (key == "heartbeat_timeout_ms") {
            config.heartbeat_timeout_ms = parse_unsigned(value, key, 20, 120000U);
        } else if (key == "shutdown_grace_ms") {
            config.shutdown_grace_ms = parse_unsigned(value, key, 10, 60000U);
        } else if (key == "max_restarts") {
            config.max_restarts = parse_unsigned(value, key, 1, 100U);
        } else if (key == "restart_window_ms") {
            config.restart_window_ms = parse_unsigned(value, key, 100, 3600000U);
        } else if (key == "restart_backoff_ms") {
            config.restart_backoff_ms = parse_unsigned(value, key, 10, 60000U);
        } else if (key == "warning_peak") {
            config.warning_peak = parse_positive_double(value, key);
        } else {
            throw ConfigError("unknown key: " + std::string(key));
        }
    }

    if (config.max_input_bytes < config.max_frame_bytes + 4U) {
        throw ConfigError("max_input_bytes must hold one complete frame");
    }
    if (config.heartbeat_timeout_ms <= config.heartbeat_interval_ms) {
        throw ConfigError("heartbeat_timeout_ms must exceed heartbeat_interval_ms");
    }
    return config;
}

ServiceConfig load_config(const std::filesystem::path& path) {
    std::ifstream input(path);
    if (!input) {
        throw ConfigError("cannot open configuration: " + path.string());
    }
    return parse_config(input);
}

} // namespace edgesentinel
