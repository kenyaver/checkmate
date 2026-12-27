#include "ChessServer.hpp"
#include "ServerConfig.hpp"
#include <asio.hpp>
#include <iostream>

int main() {
    std::cout << std::unitbuf;

    const auto cfg = checkmate::net::ServerConfig::from_env();
    if (!cfg.has_value()) {
        return 1;
    }

    try {
        asio::io_context io;
        checkmate::net::ChessServer server(io, cfg->port, cfg->time_control);
        io.run();
    } catch (const std::exception& e) {
        std::cerr << "[Server Error] " << e.what() << "\n";
        return 1;
    }
}
