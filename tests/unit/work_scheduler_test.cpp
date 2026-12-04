#include "edgesentinel/bounded_priority_queue.hpp"
#include "edgesentinel/work_scheduler.hpp"

#include <poll.h>

#include <atomic>
#include <chrono>
#include <latch>
#include <memory>
#include <stop_token>
#include <string>
#include <vector>

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

namespace {

using namespace std::chrono_literals;

[[nodiscard]] edgesentinel::TelemetryRequest request(std::string id) {
    edgesentinel::TelemetryRequest value;
    value.request_id = std::move(id);
    value.device_id = "pump-01";
    value.samples.fill(0.25);
    return value;
}

void wait_for_completion(int descriptor) {
    pollfd event{descriptor, POLLIN, 0};
    ASSERT_EQ(::poll(&event, 1, 2000), 1);
    ASSERT_NE(event.revents & POLLIN, 0);
}

class CountingBackend final : public edgesentinel::IMonitoringBackend {
  public:
    explicit CountingBackend(std::atomic<std::size_t>& calls) : calls_(calls) {}

    [[nodiscard]] edgesentinel::ThresholdResult
    evaluate(const edgesentinel::TelemetryRequest& telemetry) override {
        ++calls_;
        return edgesentinel::evaluate_threshold(telemetry, 1.0);
    }

  private:
    std::atomic<std::size_t>& calls_;
};

struct BlockingState final {
    std::latch entered{1};
    std::latch release{1};
};

class BlockingBackend final : public edgesentinel::IMonitoringBackend {
  public:
    explicit BlockingBackend(BlockingState& state) : state_(state) {}

    [[nodiscard]] edgesentinel::ThresholdResult
    evaluate(const edgesentinel::TelemetryRequest& telemetry) override {
        state_.entered.count_down();
        state_.release.wait();
        return edgesentinel::evaluate_threshold(telemetry, 1.0);
    }

  private:
    BlockingState& state_;
};

TEST(BoundedPriorityQueueTest, EnforcesCapacityAndClosure) {
    edgesentinel::BoundedPriorityQueue<int> queue(2);
    EXPECT_TRUE(queue.try_push(1, edgesentinel::QueuePriority::normal));
    EXPECT_TRUE(queue.try_push(2, edgesentinel::QueuePriority::high));
    EXPECT_FALSE(queue.try_push(3, edgesentinel::QueuePriority::normal));
    EXPECT_EQ(queue.size(), 2U);

    const auto pending = queue.close_and_take_all();
    ASSERT_EQ(pending.size(), 2U);
    EXPECT_EQ(pending[0], 2);
    EXPECT_EQ(pending[1], 1);
    EXPECT_FALSE(queue.try_push(4, edgesentinel::QueuePriority::high));
    EXPECT_FALSE(queue.wait_pop(std::stop_token{}).has_value());
}

TEST(BoundedPriorityQueueTest, LimitsHighPriorityBurstToPreventStarvation) {
    edgesentinel::BoundedPriorityQueue<int> queue(6, 4);
    for (int value = 1; value <= 5; ++value) {
        ASSERT_TRUE(queue.try_push(value, edgesentinel::QueuePriority::high));
    }
    ASSERT_TRUE(queue.try_push(6, edgesentinel::QueuePriority::normal));

    std::vector<int> observed;
    for (int index = 0; index < 6; ++index) {
        auto value = queue.wait_pop(std::stop_token{});
        ASSERT_TRUE(value.has_value());
        observed.push_back(*value);
    }
    EXPECT_EQ(observed, (std::vector<int>{1, 2, 3, 4, 6, 5}));
}

TEST(WorkSchedulerTest, InjectedClockExpiresBeforeDispatchWithoutCallingBackend) {
    std::atomic<std::size_t> calls{};
    const auto fixed_now = std::chrono::steady_clock::time_point{10s};
    edgesentinel::WorkScheduler scheduler(1, 1, std::make_unique<CountingBackend>(calls),
                                          [fixed_now] { return fixed_now; });

    ASSERT_TRUE(scheduler.try_submit(
        edgesentinel::WorkItem{{17, 9}, request("expired-1"), fixed_now, fixed_now},
        edgesentinel::QueuePriority::normal));
    wait_for_completion(scheduler.completion_fd());
    const auto completions = scheduler.take_completions();

    ASSERT_EQ(completions.size(), 1U);
    EXPECT_EQ(completions[0].connection, (edgesentinel::ConnectionToken{17, 9}));
    EXPECT_EQ(completions[0].request_id, "expired-1");
    EXPECT_EQ(nlohmann::json::parse(completions[0].response)["status"], "DEADLINE_EXCEEDED");
    EXPECT_EQ(calls.load(), 0U);
}

TEST(WorkSchedulerTest, SaturationRejectsAndShutdownAccountsForEveryAdmission) {
    BlockingState state;
    edgesentinel::WorkScheduler scheduler(1, 1, std::make_unique<BlockingBackend>(state));
    const auto deadline = std::chrono::steady_clock::now() + 10s;

    ASSERT_TRUE(scheduler.try_submit(
        edgesentinel::WorkItem{
            {21, 1}, request("active"), deadline, std::chrono::steady_clock::now()},
        edgesentinel::QueuePriority::normal));
    state.entered.wait();
    ASSERT_TRUE(scheduler.try_submit(
        edgesentinel::WorkItem{
            {21, 1}, request("pending"), deadline, std::chrono::steady_clock::now()},
        edgesentinel::QueuePriority::high));
    EXPECT_FALSE(scheduler.try_submit(
        edgesentinel::WorkItem{
            {21, 1}, request("rejected"), deadline, std::chrono::steady_clock::now()},
        edgesentinel::QueuePriority::normal));

    state.release.count_down();
    scheduler.shutdown();
    const auto completions = scheduler.take_completions();
    ASSERT_EQ(completions.size(), 2U);
    EXPECT_EQ(completions[0].connection, (edgesentinel::ConnectionToken{21, 1}));
    EXPECT_EQ(completions[1].connection, (edgesentinel::ConnectionToken{21, 1}));
}

} // namespace
