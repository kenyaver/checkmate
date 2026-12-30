#include "common.hpp"

#include <asio.hpp>
#include <atomic>
#include <iostream>
#include <string>
#include <thread>
#include <raylib.h>


using asio::ip::tcp;

class SimpleClient {
public:
    SimpleClient(asio::io_context& io_context)
        : io_context_(io_context), socket_(io_context) {}

    void connect(const std::string& host, const std::string& port) {
        tcp::resolver resolver(io_context_);
        auto endpoints = resolver.resolve(host, port);
        asio::connect(socket_, endpoints);
        std::cout << "Подключено к " << host << ":" << port << ". Ожидаем соперника...\n";

        // Запускаем асинхронное чтение сообщений от сервера
        do_read();
    }

    void send_line(const std::string& line) {
        // Передаем отправку в поток io_context через post, чтобы избежать гонки потоков
        asio::post(io_context_, [this, msg = line + "\n"]() {
            if (!socket_.is_open()) {
                return;
            }
            asio::error_code ec;
            asio::write(socket_, asio::buffer(msg), ec);
            if (ec) {
                std::cerr << "\n[Ошибка отправки]: " << ec.message() << "\n";
            }
        });
    }

    void close() {
        asio::post(io_context_, [this]() {
            checkmate::net::close_socket(socket_);
        });
    }

    bool is_connected() const { return connected_; }

private:
    void do_read() {
        asio::async_read_until(
            socket_,
            read_buf_,
            '\n',
            [this](const asio::error_code& ec, std::size_t) {
                if (ec) {
                    std::cout << "\n[Соединение с сервером закрыто]\n";
                    connected_ = false;
                    return;
                }

                std::istream is(&read_buf_);
                std::string line;
                std::getline(is, line);
                if (!line.empty() && line.back() == '\r') {
                    line.pop_back();
                }

                std::cout << "\n<Сервер>: " << line << "\n> " << std::flush;

                if (line.rfind("GAME_OVER", 0) == 0 || line == "OPPONENT_DISCONNECTED") {
                    connected_ = false;
                    checkmate::net::close_socket(socket_);
                    return;
                }

                // Продолжаем слушать следующее сообщение
                do_read();
            });
    }

    asio::io_context& io_context_;
    tcp::socket socket_;
    asio::streambuf read_buf_;
    std::atomic<bool> connected_{true};
};


int main() {
    const int screenWidth = 900;
    const int screenHeight = 700;

    InitWindow(screenWidth, screenHeight, "Checkmate");
    SetTargetFPS(60);

    while (!WindowShouldClose()) {
        BeginDrawing();
        ClearBackground(Color{30, 30, 35, 255});
        DrawText("Checkmate GUI (raylib) работает!", 240, 330, 24, RAYWHITE);
        EndDrawing();
    }

    CloseWindow();
    return 0;
}
