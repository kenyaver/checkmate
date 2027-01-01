/**
 * @file ChessServer.cpp
 * @brief Реализация сервера ChessServer: лобби, подбор соперников (QUICK_MATCH), приватные комнаты (CREATE/JOIN) и приём сокетов.
 * @details Doxygen-документация методов и полей класса находится в ChessServer.hpp.
 */

#include "ChessServer.hpp"

#include "common.hpp"
#include "movegen.hpp"

#include <random>

namespace checkmate::net {

std::string ChessServer::generate_room_code() {
    static constexpr std::string_view kAlphabet = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
    thread_local std::mt19937 rng{std::random_device{}()};
    std::uniform_int_distribution<std::size_t> dist(0, kAlphabet.size() - 1);

    std::string code(6, 'A');
    do {
        for (char& ch : code) {
            ch = kAlphabet[dist(rng)];
        }
    } while (rooms_.contains(code));

    return code;
}

void ChessServer::start_session(const std::shared_ptr<WaitingPlayer>& white_waiter,
                                const std::shared_ptr<WaitingPlayer>& black_waiter,
                                std::string fen) {
    white_waiter->matched = true;
    black_waiter->matched = true;

    asio::error_code ec;
    [[maybe_unused]] const auto cancel_w = white_waiter->conn->socket.cancel(ec);
    [[maybe_unused]] const auto cancel_b = black_waiter->conn->socket.cancel(ec);

    auto session = std::make_shared<GameSession>(
        ++next_session_id_,
        std::move(white_waiter->conn),
        std::move(black_waiter->conn),
        time_control_,
        std::move(fen));
    session->start();
}

void ChessServer::handle_new_connection(tcp::socket socket) {
    asio::error_code ec;
    const auto endpoint = socket.remote_endpoint(ec);
    std::cout << "[Server] Подключился клиент: "
              << (ec ? "unknown" : endpoint.address().to_string()) << "\n";

    auto waiter = std::make_shared<WaitingPlayer>(std::move(socket));
    read_from_waiting(waiter);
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
            } else if (line == "QUICK_MATCH") {
                if (!waiting_player_) {
                    waiting_player_ = waiter;
                    send_to_waiting(waiter, "WAITING_OPPONENT");
                } else if (waiting_player_ == waiter) {
                    send_to_waiting(waiter, "WAITING_OPPONENT");
                } else {
                    auto white_waiter = std::move(waiting_player_);
                    waiting_player_.reset();
                    start_session(white_waiter, waiter, std::string(checkmate::Position::startFEN));
                    return;
                }
            } else if (line == "CREATE" || line.rfind("CREATE ", 0) == 0) {
                if (waiting_player_ == waiter) {
                    waiting_player_.reset();
                }
                std::erase_if(rooms_, [&](const auto& item) { return item.second.host == waiter; });

                std::string fen = (line.size() > 7)
                                      ? line.substr(7)
                                      : std::string(checkmate::Position::startFEN);

                checkmate::Position probe;
                if (!probe.try_set_from_fen(fen) ||
                    checkmate::is_king_in_check(probe, ~probe.side_to_move()) ||
                    checkmate::get_game_status(probe) != checkmate::GameStatus::InProgress) {
                    send_to_waiting(waiter, "INVALID_FEN");
                } else {
                    const std::string code = generate_room_code();
                    rooms_.emplace(code, PrivateRoom{waiter, std::move(fen)});
                    send_to_waiting(waiter, "ROOM_CREATED " + code);
                }
            } else if (line.rfind("JOIN ", 0) == 0) {
                const std::string code = line.substr(5);
                const auto it = rooms_.find(code);
                if (it == rooms_.end() || it->second.host == waiter) {
                    send_to_waiting(waiter, "ROOM_NOT_FOUND");
                } else {
                    if (waiting_player_ == waiter) {
                        waiting_player_.reset();
                    }
                    std::erase_if(rooms_, [&](const auto& item) {
                        return item.first != code && item.second.host == waiter;
                    });

                    PrivateRoom room = std::move(it->second);
                    rooms_.erase(it);
                    start_session(room.host, waiter, std::move(room.fen));
                    return;
                }
            } else {
                send_to_waiting(waiter, "INVALID");
            }

            if (!waiter->matched) {
                read_from_waiting(waiter);
            }
        });
}

void ChessServer::drop_waiting_player(const std::shared_ptr<WaitingPlayer>& waiter) {
    bool removed = false;
    if (waiting_player_ == waiter) {
        waiting_player_.reset();
        removed = true;
    }
    if (std::erase_if(rooms_, [&](const auto& item) { return item.second.host == waiter; }) > 0) {
        removed = true;
    }
    if (removed) {
        std::cout << "[Server] Ожидающий игрок отключился.\n";
    }
    close_socket(waiter->conn->socket);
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

} // namespace checkmate::net
