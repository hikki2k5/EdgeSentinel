#include "edgesentinel/work_scheduler.hpp"

#include <errno.h>
#include <sys/eventfd.h>
#include <unistd.h>

#include <array>
#include <stdexcept>
#include <system_error>
#include <utility>

namespace edgesentinel {

ThresholdBackend::ThresholdBackend(double warning_peak, std::chrono::milliseconds processing_delay)
    : warning_peak_(warning_peak), processing_delay_(processing_delay) {}

ThresholdResult ThresholdBackend::evaluate(const TelemetryRequest& request) {
    if (processing_delay_.count() > 0) {
        std::this_thread::sleep_for(processing_delay_);
    }
    return evaluate_threshold(request, warning_peak_);
}

WorkScheduler::WorkScheduler(std::size_t workers, std::size_t queue_capacity,
                             std::unique_ptr<IMonitoringBackend> backend, Clock clock)
    : queue_(queue_capacity), max_in_flight_(queue_capacity + workers),
      backend_(std::move(backend)), clock_(std::move(clock)),
      completion_fd_(::eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC)) {
    if (workers == 0U || !backend_ || !clock_ || !completion_fd_) {
        throw std::invalid_argument("invalid work scheduler configuration");
    }
    workers_.reserve(workers);
    for (std::size_t index = 0; index < workers; ++index) {
        workers_.emplace_back([this](std::stop_token stop) { worker_loop(stop); });
    }
}

WorkScheduler::~WorkScheduler() { shutdown(); }

bool WorkScheduler::try_submit(WorkItem item, QueuePriority priority) {
    std::lock_guard lock(completion_mutex_);
    if (stopped_ || in_flight_ >= max_in_flight_) {
        return false;
    }
    if (!queue_.try_push(std::move(item), priority)) {
        return false;
    }
    ++in_flight_;
    return true;
}

std::vector<WorkCompletion> WorkScheduler::take_completions() {
    std::uint64_t wakeups = 0;
    while (::read(completion_fd_.get(), &wakeups, sizeof(wakeups)) < 0 && errno == EINTR) {
    }
    std::lock_guard lock(completion_mutex_);
    std::vector<WorkCompletion> result;
    result.reserve(completions_.size());
    while (!completions_.empty()) {
        result.push_back(std::move(completions_.front()));
        completions_.pop_front();
    }
    in_flight_ -= result.size();
    return result;
}

void WorkScheduler::shutdown() {
    {
        std::lock_guard lock(completion_mutex_);
        if (stopped_) {
            return;
        }
        stopped_ = true;
    }
    auto pending = queue_.close_and_take_all();
    for (auto& item : pending) {
        publish(WorkCompletion{
            item.connection, item.request.request_id,
            make_error_response(item.request.request_id, "UNAVAILABLE", "service is stopping"),
            item.deadline, item.admitted_at, true, false, std::nullopt});
    }
    for (auto& worker : workers_) {
        worker.request_stop();
    }
    workers_.clear();
}

void WorkScheduler::worker_loop(std::stop_token stop) {
    while (auto item = queue_.wait_pop(stop)) {
        std::string response;
        bool failed = false;
        bool expired = false;
        std::optional<ThresholdResult> result;
        if (clock_() >= item->deadline) {
            response = make_error_response(item->request.request_id, "DEADLINE_EXCEEDED",
                                           "expired before dispatch");
            failed = true;
            expired = true;
        } else {
            try {
                result = backend_->evaluate(item->request);
                response = make_result_response(item->request, *result);
            } catch (const std::exception&) {
                response = make_error_response(item->request.request_id, "INTERNAL_ERROR",
                                               "monitoring backend failed");
                failed = true;
            }
        }
        publish(WorkCompletion{item->connection, item->request.request_id, std::move(response),
                               item->deadline, item->admitted_at, failed, expired,
                               std::move(result)});
    }
}

void WorkScheduler::publish(WorkCompletion completion) {
    {
        std::lock_guard lock(completion_mutex_);
        completions_.push_back(std::move(completion));
    }
    constexpr std::uint64_t one = 1U;
    ssize_t result = -1;
    do {
        result = ::write(completion_fd_.get(), &one, sizeof(one));
    } while (result < 0 && errno == EINTR);
    if (result < 0 && errno != EAGAIN) {
        throw std::system_error(errno, std::generic_category(), "eventfd write");
    }
}

} // namespace edgesentinel
