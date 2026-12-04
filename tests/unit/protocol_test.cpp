#include "edgesentinel/protocol.hpp"

#include <nlohmann/json.hpp>

#include <cmath>
#include <limits>
#include <string>
#include <variant>

#include <gtest/gtest.h>

namespace {

using Json = nlohmann::json;

[[nodiscard]] std::string telemetry_payload(double sample, std::string request_id = "r-1") {
    return Json{{"version", 1},
                {"type", "telemetry"},
                {"request_id", std::move(request_id)},
                {"device_id", "pump-01"},
                {"sequence", 42U},
                {"sample_rate_hz", 1024},
                {"samples", std::vector<double>(256U, sample)},
                {"priority", "normal"}}
        .dump();
}

TEST(ProtocolTest, ParsesAndEvaluatesNormalTelemetry) {
    const auto parsed = edgesentinel::parse_request(telemetry_payload(0.25));
    ASSERT_TRUE(parsed.request.has_value()) << parsed.error;
    const auto& request = std::get<edgesentinel::TelemetryRequest>(*parsed.request);
    EXPECT_EQ(request.request_id, "r-1");
    EXPECT_EQ(request.device_id, "pump-01");
    const auto result = edgesentinel::evaluate_threshold(request, 1.0);
    EXPECT_EQ(result.decision, "NORMAL");
    EXPECT_DOUBLE_EQ(result.peak, 0.25);
    EXPECT_NEAR(result.rms, 0.25, 1e-12);
}

TEST(ProtocolTest, WarningThresholdIsInclusive) {
    const auto parsed = edgesentinel::parse_request(telemetry_payload(-1.0));
    ASSERT_TRUE(parsed.request.has_value());
    const auto result = edgesentinel::evaluate_threshold(
        std::get<edgesentinel::TelemetryRequest>(*parsed.request), 1.0);
    EXPECT_EQ(result.decision, "WARNING");
    EXPECT_DOUBLE_EQ(result.peak, 1.0);
}

TEST(ProtocolTest, RmsRemainsFiniteForFiniteExtremeSamples) {
    auto parsed = edgesentinel::parse_request(telemetry_payload(0.1));
    ASSERT_TRUE(parsed.request.has_value());
    auto& request = std::get<edgesentinel::TelemetryRequest>(*parsed.request);
    request.samples.fill(std::numeric_limits<double>::max());
    const auto result = edgesentinel::evaluate_threshold(request, 1.0);
    EXPECT_TRUE(std::isfinite(result.rms));
    EXPECT_EQ(result.rms, std::numeric_limits<double>::max());
    EXPECT_EQ(result.decision, "WARNING");
}

TEST(ProtocolTest, ParsesStrictStatusRequest) {
    const auto parsed =
        edgesentinel::parse_request(R"({"version":1,"type":"status","request_id":"status-1"})");
    ASSERT_TRUE(parsed.request.has_value()) << parsed.error;
    EXPECT_TRUE(std::holds_alternative<edgesentinel::StatusRequest>(*parsed.request));
}

TEST(ProtocolTest, RejectsUnknownFieldsAndInvalidSamples) {
    Json unknown = Json::parse(telemetry_payload(0.1));
    unknown["command"] = "crash";
    EXPECT_FALSE(edgesentinel::parse_request(unknown.dump()).request.has_value());

    Json short_samples = Json::parse(telemetry_payload(0.1));
    short_samples["samples"] = std::vector<double>(255U, 0.1);
    EXPECT_FALSE(edgesentinel::parse_request(short_samples.dump()).request.has_value());
}

TEST(ProtocolTest, RejectsUnsafeIdentifiersAndMalformedJson) {
    EXPECT_FALSE(edgesentinel::parse_request(telemetry_payload(0.1, "bad id")).request.has_value());
    EXPECT_FALSE(edgesentinel::parse_request("{not-json").request.has_value());
}

TEST(ProtocolTest, FailureResponseNeverLooksHealthy) {
    const Json response =
        Json::parse(edgesentinel::make_error_response("r-1", "INVALID_REQUEST", "bad request"));
    EXPECT_EQ(response["decision"], "UNKNOWN");
    EXPECT_TRUE(response["score"].is_null());
}

TEST(ProtocolTest, FramesSerializedPayload) {
    const std::string framed = edgesentinel::frame_payload("abc");
    ASSERT_EQ(framed.size(), 7U);
    EXPECT_EQ(static_cast<unsigned char>(framed[0]), 0U);
    EXPECT_EQ(static_cast<unsigned char>(framed[3]), 3U);
    EXPECT_EQ(framed.substr(4), "abc");
}

} // namespace
