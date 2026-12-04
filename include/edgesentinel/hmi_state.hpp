#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <string>
#include <string_view>
#include <utility>

namespace edgesentinel {

class HmiState final {
  public:
    using TimePoint = std::chrono::steady_clock::time_point;

    void connected(TimePoint now) {
        connected_ = true;
        stale_ = true;
        last_update_ = now;
        record("connected");
    }
    void disconnected() {
        connected_ = false;
        stale_ = true;
        equipment_ = "UNKNOWN";
        record("disconnected");
    }
    void update(std::string_view equipment, std::uint64_t latency_us, TimePoint now) {
        connected_ = true;
        stale_ = false;
        equipment_ = equipment == "NORMAL" || equipment == "WARNING" ? equipment : "UNKNOWN";
        last_update_ = now;
        latencies_.push_back(latency_us);
        if (latencies_.size() > max_history) {
            latencies_.pop_front();
        }
    }
    void tick(TimePoint now) {
        if (!connected_ || now - last_update_ >= std::chrono::seconds(2)) {
            stale_ = true;
            equipment_ = "UNKNOWN";
        }
    }

    [[nodiscard]] bool connected_value() const noexcept { return connected_; }
    [[nodiscard]] bool stale() const noexcept { return stale_; }
    [[nodiscard]] const std::string& equipment() const noexcept { return equipment_; }
    [[nodiscard]] std::size_t latency_count() const noexcept { return latencies_.size(); }
    [[nodiscard]] std::size_t event_count() const noexcept { return events_.size(); }

  private:
    void record(std::string event) {
        events_.push_back(std::move(event));
        if (events_.size() > max_events) {
            events_.pop_front();
        }
    }

    static constexpr std::size_t max_history = 300U;
    static constexpr std::size_t max_events = 64U;
    bool connected_{};
    bool stale_{true};
    std::string equipment_{"UNKNOWN"};
    TimePoint last_update_{};
    std::deque<std::uint64_t> latencies_;
    std::deque<std::string> events_;
};

} // namespace edgesentinel
