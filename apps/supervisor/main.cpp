#include "edgesentinel/config.hpp"
#include "edgesentinel/unique_fd.hpp"

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <sys/signalfd.h>
#include <sys/wait.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <deque>
#include <exception>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>

namespace {
using Clock = std::chrono::steady_clock;

struct Child final {
    pid_t pid{-1};
    edgesentinel::UniqueFd heartbeat;
};

void log_event(std::string_view event, pid_t pid, std::string_view detail = {}) {
    std::cout << "{\"event\":\"" << event << "\",\"pid\":" << pid;
    if (!detail.empty()) {
        std::cout << ",\"detail\":\"" << detail << '"';
    }
    std::cout << "}" << std::endl;
}

[[nodiscard]] Child spawn_child(const std::string& daemon, const std::string& config) {
    std::array<int, 2> pipe_descriptors{};
    if (::pipe2(pipe_descriptors.data(), O_NONBLOCK | O_CLOEXEC) < 0) {
        throw std::runtime_error("pipe2 failed");
    }
    edgesentinel::UniqueFd read_end(pipe_descriptors[0]);
    edgesentinel::UniqueFd write_end(pipe_descriptors[1]);
    const pid_t pid = ::fork();
    if (pid < 0) {
        throw std::runtime_error("fork failed");
    }
    if (pid == 0) {
        read_end.reset();
        const int flags = ::fcntl(write_end.get(), F_GETFD);
        if (flags < 0 || ::fcntl(write_end.get(), F_SETFD, flags & ~FD_CLOEXEC) < 0) {
            ::_exit(126);
        }
        const std::string descriptor = std::to_string(write_end.get());
        if (::setenv("EDGESENTINEL_HEARTBEAT_FD", descriptor.c_str(), 1) < 0) {
            ::_exit(126);
        }
        if (config.empty()) {
            ::execl(daemon.c_str(), daemon.c_str(), static_cast<char*>(nullptr));
        } else {
            ::execl(daemon.c_str(), daemon.c_str(), config.c_str(), static_cast<char*>(nullptr));
        }
        ::_exit(127);
    }
    write_end.reset();
    log_event("child_started", pid);
    return Child{pid, std::move(read_end)};
}

[[nodiscard]] bool reap_if_exited(pid_t pid, int& status) {
    const pid_t result = ::waitpid(pid, &status, WNOHANG);
    if (result < 0 && errno != EINTR) {
        throw std::runtime_error("waitpid failed");
    }
    return result == pid;
}

void stop_child(Child& child, std::chrono::milliseconds grace) {
    if (child.pid <= 0) {
        return;
    }
    static_cast<void>(::kill(child.pid, SIGTERM));
    const auto deadline = Clock::now() + grace;
    int status{};
    while (Clock::now() < deadline) {
        if (reap_if_exited(child.pid, status)) {
            log_event("child_stopped", child.pid);
            child.pid = -1;
            return;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    static_cast<void>(::kill(child.pid, SIGKILL));
    while (::waitpid(child.pid, &status, 0) < 0 && errno == EINTR) {
    }
    log_event("child_killed", child.pid, "shutdown_timeout");
    child.pid = -1;
}

[[nodiscard]] edgesentinel::UniqueFd make_signal_fd() {
    sigset_t mask{};
    if (::sigemptyset(&mask) < 0 || ::sigaddset(&mask, SIGINT) < 0 ||
        ::sigaddset(&mask, SIGTERM) < 0) {
        throw std::runtime_error("signal mask setup failed");
    }
    if (::pthread_sigmask(SIG_BLOCK, &mask, nullptr) != 0) {
        throw std::runtime_error("pthread_sigmask failed");
    }
    edgesentinel::UniqueFd descriptor(::signalfd(-1, &mask, SFD_NONBLOCK | SFD_CLOEXEC));
    if (!descriptor) {
        throw std::runtime_error("signalfd failed");
    }
    return descriptor;
}

[[nodiscard]] bool shutdown_requested(int signal_fd) {
    signalfd_siginfo information{};
    return ::read(signal_fd, &information, sizeof(information)) ==
           static_cast<ssize_t>(sizeof(information));
}
} // namespace

int main(int argc, char* argv[]) {
    if (argc < 2 || argc > 3) {
        std::cerr << "usage: edge_supervisor <edge_daemon> [config]\n";
        return 64;
    }
    try {
        const std::string daemon = argv[1];
        const std::string config_path = argc == 3 ? argv[2] : "";
        const auto config = config_path.empty() ? edgesentinel::ServiceConfig{}
                                                : edgesentinel::load_config(config_path);
        auto signal_fd = make_signal_fd();
        Child child = spawn_child(daemon, config_path);
        auto last_heartbeat = Clock::now();
        std::deque<Clock::time_point> restarts;

        while (true) {
            std::array<pollfd, 2> descriptors{
                {{signal_fd.get(), POLLIN, 0}, {child.heartbeat.get(), POLLIN, 0}}};
            const int poll_result = ::poll(descriptors.data(), descriptors.size(), 50);
            if (poll_result < 0 && errno != EINTR) {
                throw std::runtime_error("poll failed");
            }
            if ((descriptors[0].revents & POLLIN) != 0 && shutdown_requested(signal_fd.get())) {
                log_event("supervisor_stopping", child.pid);
                stop_child(child, std::chrono::milliseconds(config.shutdown_grace_ms));
                return 0;
            }
            if ((descriptors[1].revents & POLLIN) != 0) {
                std::array<std::uint8_t, 256> heartbeats{};
                while (::read(child.heartbeat.get(), heartbeats.data(), heartbeats.size()) > 0) {
                    last_heartbeat = Clock::now();
                }
            }

            int status{};
            bool failed = reap_if_exited(child.pid, status);
            if (!failed && Clock::now() - last_heartbeat >
                               std::chrono::milliseconds(config.heartbeat_timeout_ms)) {
                log_event("heartbeat_timeout", child.pid);
                stop_child(child, std::chrono::milliseconds(config.shutdown_grace_ms));
                failed = true;
            }
            if (!failed) {
                continue;
            }

            log_event("child_failed", child.pid);
            child.pid = -1;
            const auto now = Clock::now();
            const auto window = std::chrono::milliseconds(config.restart_window_ms);
            while (!restarts.empty() && now - restarts.front() > window) {
                restarts.pop_front();
            }
            if (restarts.size() >= config.max_restarts) {
                log_event("restart_limit_reached", -1);
                return 3;
            }
            restarts.push_back(now);
            const std::size_t shift = std::min<std::size_t>(restarts.size() - 1U, 4U);
            const auto backoff =
                std::chrono::milliseconds(config.restart_backoff_ms * (1U << shift));
            pollfd signal_poll{signal_fd.get(), POLLIN, 0};
            if (::poll(&signal_poll, 1, static_cast<int>(backoff.count())) > 0 &&
                shutdown_requested(signal_fd.get())) {
                return 0;
            }
            child = spawn_child(daemon, config_path);
            last_heartbeat = Clock::now();
        }
    } catch (const std::exception& error) {
        std::cerr << "supervisor error: " << error.what() << '\n';
        return 2;
    }
}
