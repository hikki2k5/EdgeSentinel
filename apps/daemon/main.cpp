#include "edgesentinel/config.hpp"
#include "edgesentinel/reactor.hpp"

#include <exception>
#include <iostream>

int main(int argc, char* argv[]) {
    try {
        const auto config =
            argc == 2 ? edgesentinel::load_config(argv[1]) : edgesentinel::ServiceConfig{};
        std::cout << "edge_daemon ready: bind=" << config.bind_address << " port=" << config.port
                  << std::endl;
        edgesentinel::Reactor reactor(config);
        return reactor.run();
    } catch (const std::exception& error) {
        std::cerr << "configuration error: " << error.what() << "\n";
        return 2;
    }
}
