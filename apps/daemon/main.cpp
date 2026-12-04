#include "edgesentinel/config.hpp"

#include <exception>
#include <iostream>

int main(int argc, char* argv[]) {
    try {
        const auto config =
            argc == 2 ? edgesentinel::load_config(argv[1]) : edgesentinel::ServiceConfig{};
        std::cout << "edge_daemon M0 bootstrap: bind=" << config.bind_address
                  << " port=" << config.port << "\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "configuration error: " << error.what() << "\n";
        return 2;
    }
}
