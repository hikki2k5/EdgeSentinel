#include "edgesentinel/reactor.hpp"

#include "edgesentinel/frame_decoder.hpp"
#include "edgesentinel/protocol.hpp"
#include "edgesentinel/unique_fd.hpp"
#include "edgesentinel/work_scheduler.hpp"

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <pthread.h>
#include <signal.h>
#include <sys/epoll.h>
#include <sys/signalfd.h>
#include <sys/socket.h>
#include <sys/timerfd.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <deque>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <system_error>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>

namespace edgesentinel {
namespace {

constexpr std::size_t max_events = 64U;
constexpr std::size_t max_accepts_per_event = 32U;
constexpr std::size_t max_read_bytes_per_event = 4096U;
// Deliberately smaller than a typical result response so the normal integration
// path exercises resumable partial writes rather than relying on socket pressure.
constexpr std::size_t max_write_bytes_per_event = 128U;

[[noreturn]] void throw_system_error(std::string_view operation) {
    throw std::system_error(errno, std::generic_category(), std::string(operation));
}

struct OutputMessage final {
    std::string bytes;
    std::size_t offset{};
    std::string request_id;
};

struct Connection final {
    Connection(UniqueFd descriptor, std::uint64_t token, const ServiceConfig& config)
        : fd(std::move(descriptor)), generation(token),
          decoder(config.max_frame_bytes, config.max_input_bytes) {}

    UniqueFd fd;
    std::uint64_t generation;
    FrameDecoder decoder;
    std::deque<OutputMessage> output;
    std::unordered_set<std::string> outstanding_ids;
    std::size_t output_bytes{};
    bool peer_closed{false};
};

} // namespace

class Reactor::Impl final {
  public:
    explicit Impl(ServiceConfig config, int heartbeat_fd)
        : config_(std::move(config)), heartbeat_fd_(heartbeat_fd) {
        create_listener();
        create_epoll();
        create_signal_fd();
        create_heartbeat_timer();
        scheduler_ = std::make_unique<WorkScheduler>(
            config_.worker_threads, config_.max_pending_jobs,
            std::make_unique<ThresholdBackend>(
                config_.warning_peak, std::chrono::milliseconds(config_.processing_delay_ms)));
        add_to_epoll(scheduler_->completion_fd(), EPOLLIN);
    }

    ~Impl() {
        scheduler_.reset();
        if (signal_mask_installed_) {
            static_cast<void>(::pthread_sigmask(SIG_SETMASK, &old_signal_mask_, nullptr));
        }
    }

    [[nodiscard]] int run() {
        std::array<epoll_event, max_events> events{};
        while (!stopping_) {
            const int count =
                ::epoll_wait(epoll_fd_.get(), events.data(), static_cast<int>(events.size()), -1);
            if (count < 0) {
                if (errno == EINTR) {
                    continue;
                }
                throw_system_error("epoll_wait");
            }
            for (int index = 0; index < count && !stopping_; ++index) {
                const epoll_event event = events[static_cast<std::size_t>(index)];
                if (event.data.fd == signal_fd_.get()) {
                    consume_signal();
                } else if (heartbeat_timer_ && event.data.fd == heartbeat_timer_.get()) {
                    emit_heartbeat();
                } else if (event.data.fd == listener_fd_.get()) {
                    accept_connections();
                } else if (event.data.fd == scheduler_->completion_fd()) {
                    consume_completions();
                } else {
                    handle_connection_event(event.data.fd, event.events);
                }
            }
        }
        scheduler_->shutdown();
        connections_.clear();
        return 0;
    }

  private:
    void create_listener() {
        UniqueFd listener(
            ::socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, IPPROTO_TCP));
        if (!listener) {
            throw_system_error("socket");
        }
        const int enabled = 1;
        if (::setsockopt(listener.get(), SOL_SOCKET, SO_REUSEADDR, &enabled, sizeof(enabled)) < 0) {
            throw_system_error("setsockopt(SO_REUSEADDR)");
        }

        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_port = htons(config_.port);
        if (::inet_pton(AF_INET, config_.bind_address.c_str(), &address.sin_addr) != 1) {
            throw std::invalid_argument("invalid IPv4 bind address");
        }
        if (::bind(listener.get(), reinterpret_cast<const sockaddr*>(&address), sizeof(address)) <
            0) {
            throw_system_error("bind");
        }
        if (::listen(listener.get(), SOMAXCONN) < 0) {
            throw_system_error("listen");
        }
        listener_fd_ = std::move(listener);
    }

    void create_epoll() {
        epoll_fd_.reset(::epoll_create1(EPOLL_CLOEXEC));
        if (!epoll_fd_) {
            throw_system_error("epoll_create1");
        }
        add_to_epoll(listener_fd_.get(), EPOLLIN);
    }

    void create_signal_fd() {
        sigset_t mask{};
        if (::sigemptyset(&mask) < 0 || ::sigaddset(&mask, SIGINT) < 0 ||
            ::sigaddset(&mask, SIGTERM) < 0 || ::sigaddset(&mask, SIGPIPE) < 0) {
            throw_system_error("sigset setup");
        }
        const int mask_result = ::pthread_sigmask(SIG_BLOCK, &mask, &old_signal_mask_);
        if (mask_result != 0) {
            throw std::system_error(mask_result, std::generic_category(), "pthread_sigmask");
        }
        signal_mask_installed_ = true;
        signal_fd_.reset(::signalfd(-1, &mask, SFD_NONBLOCK | SFD_CLOEXEC));
        if (!signal_fd_) {
            static_cast<void>(::pthread_sigmask(SIG_SETMASK, &old_signal_mask_, nullptr));
            signal_mask_installed_ = false;
            throw_system_error("signalfd");
        }
        try {
            add_to_epoll(signal_fd_.get(), EPOLLIN);
        } catch (...) {
            static_cast<void>(::pthread_sigmask(SIG_SETMASK, &old_signal_mask_, nullptr));
            signal_mask_installed_ = false;
            throw;
        }
    }

    void create_heartbeat_timer() {
        if (!heartbeat_fd_) {
            return;
        }
        heartbeat_timer_.reset(::timerfd_create(CLOCK_MONOTONIC, TFD_NONBLOCK | TFD_CLOEXEC));
        if (!heartbeat_timer_) {
            throw_system_error("timerfd_create");
        }
        const auto interval = std::chrono::milliseconds(config_.heartbeat_interval_ms);
        itimerspec timer{};
        timer.it_interval.tv_sec = interval.count() / 1000;
        timer.it_interval.tv_nsec = (interval.count() % 1000) * 1000000;
        timer.it_value = timer.it_interval;
        if (::timerfd_settime(heartbeat_timer_.get(), 0, &timer, nullptr) < 0) {
            throw_system_error("timerfd_settime");
        }
        add_to_epoll(heartbeat_timer_.get(), EPOLLIN);
    }

    void emit_heartbeat() {
        std::uint64_t expirations{};
        if (::read(heartbeat_timer_.get(), &expirations, sizeof(expirations)) < 0 &&
            errno != EAGAIN && errno != EWOULDBLOCK) {
            throw_system_error("read(timerfd)");
        }
        constexpr std::uint8_t heartbeat = 1U;
        const ssize_t result = ::write(heartbeat_fd_.get(), &heartbeat, sizeof(heartbeat));
        if (result < 0 && errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) {
            stopping_ = true;
        }
    }

    void add_to_epoll(int fd, std::uint32_t events) {
        epoll_event event{};
        event.events = events;
        event.data.fd = fd;
        if (::epoll_ctl(epoll_fd_.get(), EPOLL_CTL_ADD, fd, &event) < 0) {
            throw_system_error("epoll_ctl(ADD)");
        }
    }

    void update_interest(const Connection& connection) {
        epoll_event event{};
        event.events = EPOLLIN | EPOLLRDHUP;
        if (!connection.output.empty()) {
            event.events |= EPOLLOUT;
        }
        event.data.fd = connection.fd.get();
        if (::epoll_ctl(epoll_fd_.get(), EPOLL_CTL_MOD, connection.fd.get(), &event) < 0) {
            throw_system_error("epoll_ctl(MOD)");
        }
    }

    void consume_signal() {
        signalfd_siginfo information{};
        const ssize_t bytes = ::read(signal_fd_.get(), &information, sizeof(information));
        if (bytes == static_cast<ssize_t>(sizeof(information))) {
            stopping_ = true;
        } else if (bytes < 0 && errno != EAGAIN && errno != EWOULDBLOCK) {
            throw_system_error("read(signalfd)");
        }
    }

    void consume_completions() {
        for (auto& completion : scheduler_->take_completions()) {
            ++completed_;
            const auto latency = std::chrono::duration_cast<std::chrono::microseconds>(
                std::chrono::steady_clock::now() - completion.admitted_at);
            total_latency_us_ +=
                static_cast<std::uint64_t>(std::max<std::int64_t>(latency.count(), 0));
            if (completion.error) {
                ++errors_;
            }
            if (completion.expired) {
                ++expired_;
            }
            const auto iterator = connections_.find(completion.connection.descriptor);
            if (iterator == connections_.end() ||
                iterator->second.generation != completion.connection.generation) {
                ++orphaned_;
                continue;
            }
            std::string response = std::move(completion.response);
            const bool late = std::chrono::steady_clock::now() >= completion.deadline;
            if (late) {
                response = make_error_response(completion.request_id, "DEADLINE_EXCEEDED",
                                               "completion exceeded deadline");
                if (!completion.expired) {
                    ++expired_;
                    if (!completion.error) {
                        ++errors_;
                    }
                }
            }
            if (!late && !completion.error && completion.result.has_value()) {
                equipment_ = completion.result->decision;
                latest_rms_ = completion.result->rms;
                latest_peak_ = completion.result->peak;
                latest_waveform_ = completion.result->waveform;
                latest_spectrum_ = completion.result->spectrum;
            } else {
                equipment_ = "UNKNOWN";
                latest_rms_.reset();
                latest_peak_.reset();
                latest_waveform_.fill(0.0);
                latest_spectrum_.fill(0.0);
            }
            if (!queue_response(iterator->second, std::move(response), completion.request_id)) {
                close_connection(iterator->first);
                continue;
            }
            update_interest(iterator->second);
        }
    }

    void accept_connections() {
        std::size_t accepted = 0;
        while (accepted < max_accepts_per_event) {
            const int descriptor =
                ::accept4(listener_fd_.get(), nullptr, nullptr, SOCK_NONBLOCK | SOCK_CLOEXEC);
            if (descriptor < 0) {
                if (errno == EAGAIN || errno == EWOULDBLOCK) {
                    return;
                }
                if (errno == EINTR) {
                    continue;
                }
                std::cerr << "accept4 failed: " << std::strerror(errno) << '\n';
                return;
            }

            ++accepted;
            UniqueFd client(descriptor);
            if (connections_.size() >= config_.max_clients) {
                continue;
            }
            add_to_epoll(descriptor, EPOLLIN | EPOLLRDHUP);
            connections_.emplace(descriptor,
                                 Connection(std::move(client), next_generation_++, config_));
        }
    }

    void handle_connection_event(int descriptor, std::uint32_t events) {
        const auto iterator = connections_.find(descriptor);
        if (iterator == connections_.end()) {
            return;
        }
        bool keep = true;
        if ((events & (EPOLLERR | EPOLLHUP)) != 0U) {
            keep = false;
        }
        if (keep && (events & EPOLLIN) != 0U) {
            keep = read_from(iterator->second);
        }
        if (keep && (events & EPOLLRDHUP) != 0U && (events & EPOLLIN) == 0U) {
            iterator->second.peer_closed = true;
            keep = !iterator->second.output.empty();
        }
        if (keep && (events & EPOLLOUT) != 0U) {
            keep = write_to(iterator->second);
        }
        if (!keep) {
            close_connection(descriptor);
            return;
        }
        update_interest(iterator->second);
    }

    [[nodiscard]] bool read_from(Connection& connection) {
        std::array<std::uint8_t, max_read_bytes_per_event> bytes{};
        ssize_t count = -1;
        do {
            count = ::recv(connection.fd.get(), bytes.data(), bytes.size(), 0);
        } while (count < 0 && errno == EINTR);

        if (count == 0) {
            connection.peer_closed = true;
            return !connection.output.empty();
        }
        if (count < 0) {
            return errno == EAGAIN || errno == EWOULDBLOCK;
        }

        std::vector<std::string> frames;
        const auto status = connection.decoder.append(
            std::span<const std::uint8_t>(bytes.data(), static_cast<std::size_t>(count)), frames);
        if (status != FrameDecodeStatus::ok) {
            ++invalid_;
            return false;
        }
        for (const auto& frame : frames) {
            ++received_;
            if (!process_frame(connection, frame)) {
                return false;
            }
        }
        return true;
    }

    [[nodiscard]] bool process_frame(Connection& connection, std::string_view frame) {
        ParseResult parsed = parse_request(frame);
        if (!parsed.request.has_value()) {
            ++invalid_;
            return queue_response(
                connection, make_error_response(parsed.request_id, "INVALID_REQUEST", parsed.error),
                {});
        }
        if (connection.outstanding_ids.contains(parsed.request_id)) {
            ++invalid_;
            return queue_response(connection,
                                  make_error_response(parsed.request_id, "INVALID_REQUEST",
                                                      "duplicate outstanding request_id"),
                                  {});
        }

        if (const auto* telemetry = std::get_if<TelemetryRequest>(&*parsed.request)) {
            if (connection.outstanding_ids.size() >= config_.max_outstanding_per_client) {
                ++busy_;
                ++errors_;
                return queue_response(connection,
                                      make_error_response(parsed.request_id, "BUSY",
                                                          "per-client outstanding limit reached"),
                                      {});
            }
            const auto admitted_at = std::chrono::steady_clock::now();
            WorkItem item{ConnectionToken{connection.fd.get(), connection.generation}, *telemetry,
                          admitted_at + std::chrono::milliseconds(config_.request_deadline_ms),
                          admitted_at};
            const QueuePriority priority = telemetry->priority == RequestPriority::high
                                               ? QueuePriority::high
                                               : QueuePriority::normal;
            if (!scheduler_->try_submit(std::move(item), priority)) {
                ++busy_;
                ++errors_;
                return queue_response(
                    connection,
                    make_error_response(parsed.request_id, "BUSY", "global work capacity reached"),
                    {});
            }
            ++admitted_;
            queue_high_water_ = std::max(queue_high_water_, scheduler_->queue_depth());
            connection.outstanding_ids.insert(parsed.request_id);
            return true;
        }

        connection.outstanding_ids.insert(parsed.request_id);
        const StatusSnapshot snapshot{connections_.size(),
                                      scheduler_->queue_depth(),
                                      scheduler_->queue_capacity(),
                                      queue_high_water_,
                                      config_.worker_threads,
                                      received_,
                                      invalid_,
                                      admitted_,
                                      completed_,
                                      errors_,
                                      busy_,
                                      expired_,
                                      orphaned_,
                                      completed_ == 0U ? 0U : total_latency_us_ / completed_,
                                      equipment_,
                                      latest_rms_,
                                      latest_peak_,
                                      latest_waveform_,
                                      latest_spectrum_};
        const std::string response = make_status_response(parsed.request_id, snapshot);
        if (!queue_response(connection, response, parsed.request_id)) {
            connection.outstanding_ids.erase(parsed.request_id);
            return false;
        }
        return true;
    }

    [[nodiscard]] bool queue_response(Connection& connection, std::string response,
                                      std::string request_id) const {
        std::string framed = frame_payload(response);
        if (framed.empty() || framed.size() > config_.max_output_bytes - connection.output_bytes) {
            return false;
        }
        connection.output_bytes += framed.size();
        connection.output.push_back(OutputMessage{std::move(framed), 0U, std::move(request_id)});
        return true;
    }

    [[nodiscard]] bool write_to(Connection& connection) {
        std::size_t budget = max_write_bytes_per_event;
        while (!connection.output.empty() && budget > 0U) {
            OutputMessage& message = connection.output.front();
            const std::size_t remaining = message.bytes.size() - message.offset;
            const std::size_t attempt = std::min(remaining, budget);
            const ssize_t count = ::send(connection.fd.get(), message.bytes.data() + message.offset,
                                         attempt, MSG_NOSIGNAL);
            if (count < 0) {
                if (errno == EINTR) {
                    continue;
                }
                return errno == EAGAIN || errno == EWOULDBLOCK;
            }
            if (count == 0) {
                return false;
            }
            const auto written = static_cast<std::size_t>(count);
            message.offset += written;
            budget -= written;
            if (message.offset == message.bytes.size()) {
                connection.output_bytes -= message.bytes.size();
                if (!message.request_id.empty()) {
                    connection.outstanding_ids.erase(message.request_id);
                }
                connection.output.pop_front();
            }
        }
        return !connection.peer_closed || !connection.output.empty();
    }

    void close_connection(int descriptor) noexcept {
        static_cast<void>(::epoll_ctl(epoll_fd_.get(), EPOLL_CTL_DEL, descriptor, nullptr));
        connections_.erase(descriptor);
    }

    ServiceConfig config_;
    std::unique_ptr<WorkScheduler> scheduler_;
    UniqueFd listener_fd_;
    UniqueFd epoll_fd_;
    UniqueFd signal_fd_;
    UniqueFd heartbeat_fd_;
    UniqueFd heartbeat_timer_;
    sigset_t old_signal_mask_{};
    bool signal_mask_installed_{false};
    bool stopping_{false};
    std::uint64_t next_generation_{1U};
    std::uint64_t received_{0U};
    std::uint64_t invalid_{0U};
    std::uint64_t orphaned_{0U};
    std::uint64_t admitted_{0U};
    std::uint64_t completed_{0U};
    std::uint64_t errors_{0U};
    std::uint64_t busy_{0U};
    std::uint64_t expired_{0U};
    std::uint64_t total_latency_us_{0U};
    std::size_t queue_high_water_{0U};
    std::string equipment_{"UNKNOWN"};
    std::optional<double> latest_rms_;
    std::optional<double> latest_peak_;
    std::array<double, dsp_display_points> latest_waveform_{};
    std::array<double, dsp_display_points> latest_spectrum_{};
    std::unordered_map<int, Connection> connections_;
};

Reactor::Reactor(ServiceConfig config, int heartbeat_fd)
    : impl_(std::make_unique<Impl>(std::move(config), heartbeat_fd)) {}
Reactor::~Reactor() = default;
Reactor::Reactor(Reactor&&) noexcept = default;
Reactor& Reactor::operator=(Reactor&&) noexcept = default;

int Reactor::run() { return impl_->run(); }

} // namespace edgesentinel
