#pragma once

#include "edgesentinel/config.hpp"

#include <memory>

namespace edgesentinel {

class Reactor final {
  public:
    explicit Reactor(ServiceConfig config, int heartbeat_fd = -1);
    ~Reactor();

    Reactor(const Reactor&) = delete;
    Reactor& operator=(const Reactor&) = delete;
    Reactor(Reactor&&) noexcept;
    Reactor& operator=(Reactor&&) noexcept;

    [[nodiscard]] int run();

  private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace edgesentinel
