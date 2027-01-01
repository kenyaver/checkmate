#pragma once

#include "common.hpp"
#include <asio.hpp>
#include <atomic>
#include <mutex>
#include <optional>
#include <queue>
#include <string>
#include <thread>

namespace checkmate::client {

class NetClient {
public:
    NetClient();
    ~NetClient();

    // Подключиться к серверу и запустить фоновый поток чтения
    void connect(const std::string& host, const std::string& port);
    void disconnect();

    // Отправить строку (например, "MOVE e2e4")
    void send_line(const std::string& line);

    // Забрать одно следующее сообщение от сервера (вызывается из главного потока GUI)
    std::optional<std::string> poll_message();

    bool is_connected() const { return connected_; }

private:
    void do_read();
    void push_message(std::string msg);

    asio::io_context io_context_;
    asio::ip::tcp::socket socket_;
    asio::streambuf read_buf_;
    std::thread net_thread_;

    std::mutex queue_mutex_;
    std::queue<std::string> incoming_messages_;
    std::atomic<bool> connected_{false};
};

} // namespace checkmate::client
