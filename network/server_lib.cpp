#include "server_lib.hpp"
#include "movegen.hpp"

#include <memory>
#include <string>

#include <utility>

namespace checkmate::net {

using asio::ip::tcp;

inline void close_socket(tcp::socket& sock) {
    if (!sock.is_open()) {
        return;
    }
    asio::error_code ec;
    [[maybe_unused]] const auto shutdown_ec = sock.shutdown(tcp::socket::shutdown_both, ec);
    [[maybe_unused]] const auto close_ec = sock.close(ec);
}

std::string status_to_string(checkmate::GameStatus status, checkmate::Color side_to_move) {
    using checkmate::Color;
    using checkmate::GameStatus;
    switch (status) {
        case GameStatus::Checkmate:
            return (side_to_move == Color::White) ? "checkmate_black" : "checkmate_white";
        case GameStatus::Stalemate:
            return "stalemate";
        case GameStatus::Draw50Moves:
            return "draw_50_moves";
        case GameStatus::DrawInsufficientMaterial:
            return "draw_insufficient_material";
        case GameStatus::DrawThreefoldRepetition:
            return "draw_threefold_repetition";
        default:
            return "in_progress";
    }
}

void GameSession::start() {
    std::cout << "[Session " << id_ << "] Партия началась.\n";

    send(0, "WELCOME white");
    send(1, "WELCOME black");
    broadcast("START");

    do_read(0);
    do_read(1);
}

void GameSession::do_read(int idx) {
    auto self = shared_from_this();
    asio::async_read_until(
        players_[idx].conn->socket,
        players_[idx].conn->read_buf,
        '\n',
        [this, self, idx](const asio::error_code& ec, std::size_t) {
            if (finished_) {
                return;
            }
            if (ec) {
                handle_disconnect(idx);
                return;
            }

            std::istream is(&players_[idx].conn->read_buf);
            std::string line;
            std::getline(is, line);
            if (!line.empty() && line.back() == '\r') {
                line.pop_back();
            }

            handle_command(idx, line);

            if (!finished_) {
                do_read(idx);
            }
        });
}

void GameSession::handle_command(int idx, std::string_view line) {
    if (line == "PING") {
        send(idx, "PONG");
        return;
    }

    if (line == "RESIGN") {
        const std::string result = (players_[idx].color == checkmate::Color::White)
                                        ? "resign_black"
                                        : "resign_white";
        std::cout << "[Session " << id_ << "] Игрок сдался: " << result << "\n";
        broadcast("GAME_OVER " + result);
        close_session();
        return;
    }

    if (line.rfind("MOVE ", 0) != 0) {
        send(idx, "INVALID");
        return;
    }

    if (pos_.side_to_move() != players_[idx].color) {
        send(idx, "NOT_YOUR_TURN");
        return;
    }

    const std::string_view move_str = line.substr(5);
    const auto parsed_move = checkmate::uci_to_move(pos_, move_str);
    if (!parsed_move.has_value()) {
        send(idx, "INVALID");
        return;
    }

    pos_.make_move(*parsed_move);
    const std::string canonical_uci = checkmate::move_to_uci(*parsed_move);
    std::cout << "[Session " << id_ << "] Ход: " << canonical_uci << "\n";

    broadcast("MOVE " + canonical_uci);

    const auto status = checkmate::get_game_status(pos_);
    if (status != checkmate::GameStatus::InProgress) {
        const std::string result = status_to_string(status, pos_.side_to_move());
        std::cout << "[Session " << id_ << "] Партия окончена: " << result << "\n";
        broadcast("GAME_OVER " + result);
        close_session();
    }
}

void GameSession::send(int idx, std::string_view msg) {
    if (finished_) {
        return;
    }
    std::string data(msg);
    data.push_back('\n');

    const bool write_in_progress = !players_[idx].conn->write_queue.empty();
    players_[idx].conn->write_queue.push_back(std::move(data));

    if (!write_in_progress) {
        do_write(idx);
    }
}

void GameSession::broadcast(std::string_view msg) {
    send(0, msg);
    send(1, msg);
}

void GameSession::do_write(int idx) {
    auto self = shared_from_this();
    asio::async_write(
        players_[idx].conn->socket,
        asio::buffer(players_[idx].conn->write_queue.front()),
        [this, self, idx](const asio::error_code& ec, std::size_t) {
            if (ec) {
                if (!finished_) {
                    handle_disconnect(idx);
                }
                return;
            }

            players_[idx].conn->write_queue.pop_front();
            if (!players_[idx].conn->write_queue.empty()) {
                do_write(idx);
            }
        });
}

void GameSession::handle_disconnect(int idx) {
    if (finished_) {
        return;
    }
    std::cout << "[Session " << id_ << "] Игрок " << (idx == 0 ? "Белые" : "Чёрные")
                << " отключился.\n";
    const int opponent_idx = 1 - idx;
    send(opponent_idx, "OPPONENT_DISCONNECTED");
    close_session();
    close_socket(players_[idx].conn->socket);
}

void GameSession::close_session() {
    finished_ = true;
}

void ChessServer::do_accept() {
    acceptor_.async_accept([this](const asio::error_code& ec, tcp::socket socket) {
        if (!ec) {
            handle_new_connection(std::move(socket));
        } else {
            std::cerr << "[Server] Ошибка accept: " << ec.message() << "\n";
        }
        do_accept();
    });
}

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
            std::make_unique<PlayerConnection>(std::move(socket)));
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
}; // checkmate::net