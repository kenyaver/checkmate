/**
 * @file server_main.cpp
 * @brief Точка входа серверного приложения: загрузка конфигурации, запуск ChessServer и обработка сигналов остановки.
 */

#include "ChessServer.hpp"
#include "ServerConfig.hpp"
#include <asio.hpp>
#include <csignal>
#include <iostream>

/**
 * @brief Точка входа сервера.
 * @details Считывает ServerConfig::from_env(), создаёт asio::io_context и ChessServer, подписывается на сигналы
 * SIGINT и SIGTERM для штатной остановки (закрытие сервера и остановка io_context), затем запускает цикл событий io.run().
 * @return 0 при штатном завершении; 1 при ошибке конфигурации окружения или при перехвате исключения std::exception.
 */
int main() {
    std::cout << std::unitbuf;

    const auto cfg = checkmate::net::ServerConfig::from_env();
    if (!cfg.has_value()) {
        return 1;
    }

    try {
        asio::io_context io;
        checkmate::net::ChessServer server(io, cfg->port, cfg->time_control);

        asio::signal_set signals(io, SIGINT, SIGTERM);
        signals.async_wait([&](const asio::error_code& ec, int signal_number) {
            if (!ec) {
                std::cout << "\n[Server] Получен сигнал завершения (" << signal_number
                          << "). Остановка сервера...\n";
                server.stop();
                io.stop();
            }
        });

        io.run();
        std::cout << "[Server] Сервер успешно остановлен.\n";
    } catch (const std::exception& e) {
        std::cerr << "[Server Error] " << e.what() << "\n";
        return 1;
    }
}