#include "edgesentinel/config.hpp"
#include "edgesentinel/reactor.hpp"

#include <charconv>
#include <cstdlib>
#include <exception>
#include <iostream>

int main(int argc, char* argv[]) {
    try {
        const auto config =
            argc == 2 ? edgesentinel::load_config(argv[1]) : edgesentinel::ServiceConfig{};
        std::cout << "edge_daemon ready: bind=" << config.bind_address << " port=" << config.port
                  << std::endl;
        int heartbeat_fd = -1;
        if (const char* value = std::getenv("EDGESENTINEL_HEARTBEAT_FD")) {
            const std::string_view text(value);
            const auto [end, error] =
                std::from_chars(text.data(), text.data() + text.size(), heartbeat_fd);
            if (error != std::errc{} || end != text.data() + text.size() || heartbeat_fd < 0) {
                throw std::runtime_error("invalid EDGESENTINEL_HEARTBEAT_FD");
            }
        }
        edgesentinel::Reactor reactor(config, heartbeat_fd);
        return reactor.run();
    } catch (const std::exception& error) {
        std::cerr << "configuration error: " << error.what() << "\n";
        return 2;
    }
}
