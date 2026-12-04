#pragma once

#include <condition_variable>
#include <cstddef>
#include <deque>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <stop_token>
#include <utility>
#include <vector>

namespace edgesentinel {

enum class QueuePriority { normal, high };

template <typename T> class BoundedPriorityQueue final {
  public:
    explicit BoundedPriorityQueue(std::size_t capacity, std::size_t high_burst_limit = 4U)
        : capacity_(capacity), high_burst_limit_(high_burst_limit) {
        if (capacity_ == 0U || high_burst_limit_ == 0U) {
            throw std::invalid_argument("queue bounds must be nonzero");
        }
    }

    [[nodiscard]] bool try_push(T value, QueuePriority priority) {
        std::lock_guard lock(mutex_);
        if (closed_ || size_unlocked() >= capacity_) {
            return false;
        }
        (priority == QueuePriority::high ? high_ : normal_).push_back(std::move(value));
        condition_.notify_one();
        return true;
    }

    [[nodiscard]] std::optional<T> wait_pop(std::stop_token stop) {
        std::unique_lock lock(mutex_);
        condition_.wait(lock, stop,
                        [this] { return closed_ || !high_.empty() || !normal_.empty(); });
        if (stop.stop_requested() || (closed_ && high_.empty() && normal_.empty())) {
            return std::nullopt;
        }
        if (!high_.empty() && (normal_.empty() || high_burst_ < high_burst_limit_)) {
            T value = std::move(high_.front());
            high_.pop_front();
            ++high_burst_;
            return value;
        }
        T value = std::move(normal_.front());
        normal_.pop_front();
        high_burst_ = 0U;
        return value;
    }

    void close() {
        std::lock_guard lock(mutex_);
        closed_ = true;
        condition_.notify_all();
    }

    [[nodiscard]] std::vector<T> close_and_take_all() {
        std::lock_guard lock(mutex_);
        closed_ = true;
        std::vector<T> pending;
        pending.reserve(size_unlocked());
        while (!high_.empty()) {
            pending.push_back(std::move(high_.front()));
            high_.pop_front();
        }
        while (!normal_.empty()) {
            pending.push_back(std::move(normal_.front()));
            normal_.pop_front();
        }
        condition_.notify_all();
        return pending;
    }

    [[nodiscard]] std::size_t size() const {
        std::lock_guard lock(mutex_);
        return size_unlocked();
    }
    [[nodiscard]] std::size_t capacity() const noexcept { return capacity_; }

  private:
    [[nodiscard]] std::size_t size_unlocked() const { return high_.size() + normal_.size(); }

    const std::size_t capacity_;
    const std::size_t high_burst_limit_;
    mutable std::mutex mutex_;
    std::condition_variable_any condition_;
    std::deque<T> high_;
    std::deque<T> normal_;
    std::size_t high_burst_{};
    bool closed_{false};
};

} // namespace edgesentinel
