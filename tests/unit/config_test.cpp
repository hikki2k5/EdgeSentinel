#include "edgesentinel/config.hpp"

#include <filesystem>
#include <sstream>
#include <string>

#include <gtest/gtest.h>

namespace {

TEST(ConfigTest, UsesDocumentedDefaults) {
    std::istringstream input{"# defaults only\n"};
    const auto config = edgesentinel::parse_config(input);

    EXPECT_EQ(config.bind_address, "127.0.0.1");
    EXPECT_EQ(config.port, 9000);
    EXPECT_EQ(config.max_clients, 128U);
    EXPECT_EQ(config.worker_threads, 4U);
    EXPECT_EQ(config.max_frame_bytes, 64U * 1024U);
    EXPECT_EQ(config.max_input_bytes, 128U * 1024U);
    EXPECT_EQ(config.max_output_bytes, 128U * 1024U);
    EXPECT_EQ(config.max_pending_jobs, 256U);
    EXPECT_EQ(config.max_outstanding_per_client, 8U);
    EXPECT_EQ(config.request_deadline_ms, 100U);
    EXPECT_EQ(config.processing_delay_ms, 0U);
    EXPECT_EQ(config.heartbeat_interval_ms, 500U);
    EXPECT_EQ(config.heartbeat_timeout_ms, 2000U);
    EXPECT_EQ(config.max_restarts, 5U);
    EXPECT_DOUBLE_EQ(config.warning_peak, 1.0);
}

TEST(ConfigTest, LoadsDeterministicFixture) {
    const auto path = std::filesystem::path{EDGESENTINEL_FIXTURE_DIR} / "minimal.conf";
    const auto config = edgesentinel::load_config(path);

    EXPECT_EQ(config.bind_address, "127.0.0.1");
    EXPECT_EQ(config.port, 9100);
    EXPECT_EQ(config.max_clients, 16U);
    EXPECT_EQ(config.worker_threads, 2U);
    EXPECT_EQ(config.max_frame_bytes, 4096U);
    EXPECT_EQ(config.max_input_bytes, 8192U);
    EXPECT_EQ(config.max_output_bytes, 8192U);
    EXPECT_EQ(config.max_pending_jobs, 32U);
    EXPECT_EQ(config.max_outstanding_per_client, 4U);
    EXPECT_EQ(config.request_deadline_ms, 250U);
    EXPECT_EQ(config.processing_delay_ms, 0U);
    EXPECT_EQ(config.heartbeat_interval_ms, 100U);
    EXPECT_EQ(config.heartbeat_timeout_ms, 500U);
    EXPECT_EQ(config.max_restarts, 3U);
    EXPECT_DOUBLE_EQ(config.warning_peak, 0.75);
}

TEST(ConfigTest, RejectsUnknownKey) {
    std::istringstream input{"remote_control=true\n"};
    EXPECT_THROW(static_cast<void>(edgesentinel::parse_config(input)), edgesentinel::ConfigError);
}

TEST(ConfigTest, RejectsDuplicateKey) {
    std::istringstream input{"port=9000\nport=9001\n"};
    EXPECT_THROW(static_cast<void>(edgesentinel::parse_config(input)), edgesentinel::ConfigError);
}

TEST(ConfigTest, RejectsMalformedLine) {
    std::istringstream input{"port:9000\n"};
    EXPECT_THROW(static_cast<void>(edgesentinel::parse_config(input)), edgesentinel::ConfigError);
}

TEST(ConfigTest, RejectsOutOfRangeValues) {
    for (const std::string value :
         {"port=0\n", "port=65536\n", "worker_threads=0\n", "max_clients=5000\n", "port=-1\n"}) {
        std::istringstream input{value};
        EXPECT_THROW(static_cast<void>(edgesentinel::parse_config(input)),
                     edgesentinel::ConfigError)
            << value;
    }
}

TEST(ConfigTest, RejectsInvalidNetworkBoundsAndThreshold) {
    for (const std::string value :
         {"max_frame_bytes=0\n", "max_input_bytes=3\n", "max_output_bytes=0\n", "warning_peak=0\n",
          "warning_peak=nan\n", "max_pending_jobs=0\n", "max_outstanding_per_client=0\n",
          "request_deadline_ms=0\n", "processing_delay_ms=1001\n", "heartbeat_interval_ms=0\n",
          "heartbeat_timeout_ms=10\n", "shutdown_grace_ms=0\n", "max_restarts=0\n",
          "restart_window_ms=10\n", "restart_backoff_ms=0\n",
          "max_frame_bytes=65536\nmax_input_bytes=4096\n"}) {
        std::istringstream input{value};
        EXPECT_THROW(static_cast<void>(edgesentinel::parse_config(input)),
                     edgesentinel::ConfigError)
            << value;
    }
}

TEST(ConfigTest, RejectsNonLoopbackBootstrapBind) {
    std::istringstream input{"bind_address=0.0.0.0\n"};
    EXPECT_THROW(static_cast<void>(edgesentinel::parse_config(input)), edgesentinel::ConfigError);
}

TEST(ConfigTest, RejectsOversizedInput) {
    std::istringstream input{std::string((16U * 1024U) + 1U, '#')};
    EXPECT_THROW(static_cast<void>(edgesentinel::parse_config(input)), edgesentinel::ConfigError);
}

TEST(ConfigTest, RejectsMissingFile) {
    EXPECT_THROW(static_cast<void>(edgesentinel::load_config("definitely-not-present.conf")),
                 edgesentinel::ConfigError);
}

} // namespace
