#include "ChessServer.hpp"

#include "common.hpp"

namespace checkmate::net {

void ChessServer::handle_new_connection(tcp::socket socket) {
    asio::error_code ec;
    const auto endpoint = socket.remote_endpoint(ec);
    std::cout << "[Server] Подключился клиент: "
            << (ec ? "unknown" : endpoint.address().to_string()) << "\n";

    if (!waiting_player_) {
        waiting_player_ = std::make_shared<WaitingPlayer>(std::move(socket));
        send_to_waiting(waiting_player_, "WAITING_OPPONENT");
        read_from_waiting(waiting_player_);
    } else {
        auto white_waiter = std::move(waiting_player_);
        waiting_player_.reset();

        white_waiter->matched = true;
        [[maybe_unused]] const auto cancel_ec = white_waiter->conn->socket.cancel(ec);

        auto session = std::make_shared<GameSession>(
            ++next_session_id_,
            std::move(white_waiter->conn),
            std::make_unique<PlayerConnection>(std::move(socket)),
            time_control_);
        session->start();
    }
}

void ChessServer::send_to_waiting(const std::shared_ptr<WaitingPlayer>& waiter, std::string_view msg) {
    if (waiter->matched) {
        return;
    }
    std::string data(msg);
    data.push_back('\n');

    const bool write_in_progress = !waiter->conn->write_queue.empty();
    waiter->conn->write_queue.push_back(std::move(data));

    if (!write_in_progress) {
        write_to_waiting(waiter);
    }
}

void ChessServer::write_to_waiting(const std::shared_ptr<WaitingPlayer>& waiter) {
    asio::async_write(
        waiter->conn->socket,
        asio::buffer(waiter->conn->write_queue.front()),
        [this, waiter](const asio::error_code& ec, std::size_t /*bytes_transferred*/) {
            if (waiter->matched) {
                return;
            }
            if (ec) {
                drop_waiting_player(waiter);
                return;
            }

            waiter->conn->write_queue.pop_front();
            if (!waiter->conn->write_queue.empty()) {
                write_to_waiting(waiter);
            }
        });
}

void ChessServer::read_from_waiting(const std::shared_ptr<WaitingPlayer>& waiter) {
    asio::async_read_until(
        waiter->conn->socket,
        waiter->conn->read_buf,
        '\n',
        [this, waiter](const asio::error_code& ec, std::size_t /*bytes_transferred*/) {
            if (waiter->matched) {
                return;
            }
            if (ec) {
                drop_waiting_player(waiter);
                return;
            }

            std::istream is(&waiter->conn->read_buf);
            std::string line;
            std::getline(is, line);
            if (!line.empty() && line.back() == '\r') {
                line.pop_back();
            }

            if (line == "PING") {
                send_to_waiting(waiter, "PONG");
            } else {
                send_to_waiting(waiter, "WAITING_OPPONENT");
            }

            read_from_waiting(waiter);
        });
}

void ChessServer::drop_waiting_player(const std::shared_ptr<WaitingPlayer>& waiter) {
    if (waiting_player_ == waiter) {
        std::cout << "[Server] Ожидающий игрок отключился из очереди.\n";
        close_socket(waiter->conn->socket);
        waiting_player_.reset();
    }
}

void ChessServer::do_accept() {
    acceptor_.async_accept([this](const asio::error_code& ec, tcp::socket socket) {
        if (ec == asio::error::operation_aborted) {
            return;
        }
        if (!ec) {
            handle_new_connection(std::move(socket));
        } else {
            std::cerr << "[Server] Ошибка accept: " << ec.message() << "\n";
        }
        do_accept();
    });
}

} // checkmate::net
