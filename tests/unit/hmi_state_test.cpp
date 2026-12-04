#include "edgesentinel/hmi_state.hpp"

#include <chrono>

#include <gtest/gtest.h>

namespace {
using namespace std::chrono_literals;

TEST(HmiStateTest, DisconnectAndStalenessNeverLookHealthy) {
    edgesentinel::HmiState state;
    const auto start = std::chrono::steady_clock::time_point{10s};
    state.connected(start);
    state.update("NORMAL", 100, start);
    EXPECT_FALSE(state.stale());
    EXPECT_EQ(state.equipment(), "NORMAL");

    state.tick(start + 2s);
    EXPECT_TRUE(state.stale());
    EXPECT_EQ(state.equipment(), "UNKNOWN");

    state.update("WARNING", 120, start + 3s);
    state.disconnected();
    EXPECT_FALSE(state.connected_value());
    EXPECT_TRUE(state.stale());
    EXPECT_EQ(state.equipment(), "UNKNOWN");
}

TEST(HmiStateTest, HistoriesAndEventsRemainBounded) {
    edgesentinel::HmiState state;
    const auto now = std::chrono::steady_clock::now();
    for (std::size_t index = 0; index < 400U; ++index) {
        state.connected(now);
        state.update("NORMAL", index, now);
    }
    EXPECT_EQ(state.latency_count(), 300U);
    EXPECT_EQ(state.event_count(), 64U);
}
} // namespace
