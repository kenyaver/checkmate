/**
 * @file GameSession.cpp
 * @brief Реализация игровой сессии GameSession: обработка команд протокола, ходы, часы, ничьи и завершение партии.
 * @details Doxygen-документация методов и полей класса находится в GameSession.hpp.
 */

#include "GameSession.hpp"
#include "common.hpp"
#include <chrono>
#include <iostream>

namespace checkmate::net {

void GameSession::start() {
    std::cout << "[Session " << id_ << "] Партия началась.\n";

    send(0, "WELCOME white");
    send(1, "WELCOME black");
    broadcast("TIME_CONTROL " + std::to_string(time_control_.base_time.count()) + " " +
              std::to_string(time_control_.increment.count()));
    broadcast("POSITION " + initial_fen_);
    broadcast("START");

    const int first_idx = (pos_.side_to_move() == Color::White) ? 0 : 1;
    start_turn_timer(first_idx);

    do_read(0);
    do_read(1);
}

void GameSession::start_turn_timer(int active_idx) {
    if(finished_) {
        return;
    }

    turn_started_at_ = std::chrono::steady_clock::now();
    const std::uint64_t token = ++turn_token_;

    timer_.expires_after(players_[active_idx].time_left);
    auto self = shared_from_this();

    timer_.async_wait([this, self, active_idx, token](const asio::error_code& ec) {
        if (ec || finished_ || token != turn_token_) {
            return;
        }

        players_[active_idx].time_left = std::chrono::milliseconds(0);
        const std::string result = (active_idx == 0) ? "timeout_white" : "timeout_black";

        std::cout << "[Session " << id_ << "] Время вышло: " << result << "\n";
        broadcast_clock();
        broadcast("GAME_OVER " + result);
        close_session();
    });
}

void GameSession::broadcast_clock() {
    broadcast("CLOCK " + std::to_string(players_[0].time_left.count()) + " " +
              std::to_string(players_[1].time_left.count()));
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

    if (line == "DRAW_OFFER") {
        if (!draw_offered_by_.has_value()) {
            draw_offered_by_ = idx;
            send(1 - idx, "DRAW_OFFERED");
        } else if (*draw_offered_by_ != idx) {
            // Встречное предложение ничьей автоматически принимает её
            std::cout << "[Session " << id_ << "] Ничья по обоюдному предложению.\n";
            broadcast("GAME_OVER draw_agreement");
            close_session();
        } else {
            send(idx, "INVALID");
        }
        return;
    }

    if (line == "DRAW_ACCEPT") {
        if (draw_offered_by_.has_value() && *draw_offered_by_ != idx) {
            std::cout << "[Session " << id_ << "] Ничья принята.\n";
            broadcast("GAME_OVER draw_agreement");
            close_session();
        } else {
            send(idx, "INVALID");
        }
        return;
    }

    if (line == "DRAW_DECLINE") {
        if (draw_offered_by_.has_value()) {
            draw_offered_by_.reset();
            send(1 - idx, "DRAW_DECLINED");
        } else {
            send(idx, "INVALID");
        }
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

    const auto now = std::chrono::steady_clock::now();
    const auto elapsed =
        std::chrono::duration_cast<std::chrono::milliseconds>(now - turn_started_at_);

    if (elapsed >= players_[idx].time_left) {
        players_[idx].time_left = std::chrono::milliseconds(0);
        const std::string result = (idx == 0) ? "timeout_white" : "timeout_black";
        std::cout << "[Session " << id_ << "] Время вышло на ходе: " << result << "\n";
        broadcast_clock();
        broadcast("GAME_OVER " + result);
        close_session();
        return;
    }

    timer_.cancel();
    players_[idx].time_left = players_[idx].time_left - elapsed + time_control_.increment;

    pos_.make_move(*parsed_move);
    draw_offered_by_.reset();

    const std::string canonical_uci = checkmate::move_to_uci(*parsed_move);
    std::cout << "[Session " << id_ << "] Ход: " << canonical_uci << "\n";

    broadcast("MOVE " + canonical_uci);
    broadcast_clock();

    const auto status = checkmate::get_game_status(pos_);
    if (status != checkmate::GameStatus::InProgress) {
        const std::string result = status_to_string(status, pos_.side_to_move());
        std::cout << "[Session " << id_ << "] Партия окончена: " << result << "\n";
        broadcast("GAME_OVER " + result);
        close_session();
        return;
    }

    start_turn_timer(1 - idx);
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
    timer_.cancel();
}

} // checkmate::net