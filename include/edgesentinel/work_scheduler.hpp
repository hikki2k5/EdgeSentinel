#pragma once

#include "edgesentinel/bounded_priority_queue.hpp"
#include "edgesentinel/protocol.hpp"
#include "edgesentinel/unique_fd.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

namespace edgesentinel {

struct ConnectionToken final {
    int descriptor{-1};
    std::uint64_t generation{};
    friend bool operator==(const ConnectionToken&, const ConnectionToken&) = default;
};

struct WorkItem final {
    ConnectionToken connection;
    TelemetryRequest request;
    std::chrono::steady_clock::time_point deadline;
    std::chrono::steady_clock::time_point admitted_at;
};

struct WorkCompletion final {
    ConnectionToken connection;
    std::string request_id;
    std::string response;
    std::chrono::steady_clock::time_point deadline;
    std::chrono::steady_clock::time_point admitted_at;
    bool error{};
    bool expired{};
    std::optional<ThresholdResult> result;
};

class IMonitoringBackend {
  public:
    virtual ~IMonitoringBackend() = default;
    [[nodiscard]] virtual ThresholdResult evaluate(const TelemetryRequest& request) = 0;
};

class ThresholdBackend final : public IMonitoringBackend {
  public:
    ThresholdBackend(double warning_peak, std::chrono::milliseconds processing_delay);
    [[nodiscard]] ThresholdResult evaluate(const TelemetryRequest& request) override;

  private:
    double warning_peak_;
    std::chrono::milliseconds processing_delay_;
};

class WorkScheduler final {
  public:
    using Clock = std::function<std::chrono::steady_clock::time_point()>;

    WorkScheduler(std::size_t workers, std::size_t queue_capacity,
                  std::unique_ptr<IMonitoringBackend> backend,
                  Clock clock = std::chrono::steady_clock::now);
    ~WorkScheduler();

    WorkScheduler(const WorkScheduler&) = delete;
    WorkScheduler& operator=(const WorkScheduler&) = delete;

    [[nodiscard]] bool try_submit(WorkItem item, QueuePriority priority);
    [[nodiscard]] std::vector<WorkCompletion> take_completions();
    [[nodiscard]] int completion_fd() const noexcept { return completion_fd_.get(); }
    [[nodiscard]] std::size_t queue_depth() const { return queue_.size(); }
    [[nodiscard]] std::size_t queue_capacity() const noexcept { return queue_.capacity(); }
    void shutdown();

  private:
    void worker_loop(std::stop_token stop);
    void publish(WorkCompletion completion);

    BoundedPriorityQueue<WorkItem> queue_;
    const std::size_t max_in_flight_;
    std::unique_ptr<IMonitoringBackend> backend_;
    Clock clock_;
    UniqueFd completion_fd_;
    std::vector<std::jthread> workers_;
    std::mutex completion_mutex_;
    std::deque<WorkCompletion> completions_;
    std::size_t in_flight_{};
    bool stopped_{false};
};

} // namespace edgesentinel
