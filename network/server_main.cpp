#include "server_lib.hpp"

#include <asio.hpp>

#include <iostream>
#include <string>

int main(int argc, char* argv[]) {
    unsigned short port = 5555;
    if (argc > 1) {
        try {
            const int parsed_port = std::stoi(argv[1]);
            if (parsed_port < 1 || parsed_port > 65535) {
                std::cerr << "Порт должен быть в диапазоне 1..65535\n";
                return 1;
            }
            port = static_cast<unsigned short>(parsed_port);
        } catch (const std::exception&) {
            std::cerr << "Некорректный номер порта\n";
            return 1;
        }
    }

    try {
        asio::io_context io;
        checkmate::net::ChessServer server(io, port);
        io.run();
    } catch (const std::exception& e) {
        std::cerr << "[Server Error] " << e.what() << "\n";
        return 1;
    }

    return 0;
}
