/**
 * @file NetClient.cpp
 * @brief Реализация сетевого клиента NetClient (подключение, отправка строк, фоновое чтение и очередь сообщений).
 * @details Doxygen-документация методов и полей класса находится в NetClient.hpp.
 */

#include "NetClient.hpp"
#include <istream>

namespace checkmate::client {

NetClient::NetClient() : socket_(io_context_) {}

NetClient::~NetClient() {
    disconnect();
}

void NetClient::connect(const std::string& host, const std::string& port) {
    asio::ip::tcp::resolver resolver(io_context_);
    auto endpoints = resolver.resolve(host, port);
    asio::connect(socket_, endpoints);

    connected_ = true;
    do_read();

    net_thread_ = std::thread([this]() {
        io_context_.run();
    });
}

void NetClient::disconnect() {
    if (!connected_.exchange(false)) {
        return;
    }
    asio::post(io_context_, [this]() {
        checkmate::net::close_socket(socket_);
    });
    if (net_thread_.joinable()) {
        net_thread_.join();
    }
}

void NetClient::send_line(const std::string& line) {
    if (!connected_) {
        return;
    }
    asio::post(io_context_, [this, msg = line + "\n"]() {
        if (!socket_.is_open()) {
            return;
        }
        asio::error_code ec;
        asio::write(socket_, asio::buffer(msg), ec);
        if (ec) {
            push_message("ERROR " + ec.message());
            connected_ = false;
        }
    });
}

std::optional<std::string> NetClient::poll_message() {
    std::lock_guard<std::mutex> lock(queue_mutex_);
    if (incoming_messages_.empty()) {
        return std::nullopt;
    }
    std::string msg = std::move(incoming_messages_.front());
    incoming_messages_.pop();
    return msg;
}

void NetClient::push_message(std::string msg) {
    std::lock_guard<std::mutex> lock(queue_mutex_);
    incoming_messages_.push(std::move(msg));
}

void NetClient::do_read() {
    asio::async_read_until(
        socket_,
        read_buf_,
        '\n',
        [this](const asio::error_code& ec, std::size_t) {
            if (ec) {
                if (connected_.exchange(false)) {
                    push_message("DISCONNECTED");
                }
                return;
            }

            std::istream is(&read_buf_);
            std::string line;
            std::getline(is, line);
            if (!line.empty() && line.back() == '\r') {
                line.pop_back();
            }

            push_message(line);
            do_read();
        });
}

} // namespace checkmate::client
