#include "movegen.hpp"
#include "position.hpp"

#include <asio.hpp>

#include <deque>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

using asio::ip::tcp;

namespace {

constexpr std::size_t kMaxLineLength = 512;

void close_socket(tcp::socket& sock) {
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

class GameSession : public std::enable_shared_from_this<GameSession> {
public:
    GameSession(int id, tcp::socket white_sock, tcp::socket black_sock)
        : id_(id),
          players_{Player{std::move(white_sock), checkmate::Color::White},
                   Player{std::move(black_sock), checkmate::Color::Black}} {}

    void start() {
        std::cout << "[Session " << id_ << "] Партия началась.\n";
        send(0, "WELCOME white");
        send(1, "WELCOME black");
        broadcast("START");

        do_read(0);
        do_read(1);
    }

private:
    struct Player {
        tcp::socket socket;
        checkmate::Color color;
        asio::streambuf read_buf{kMaxLineLength};
        std::deque<std::string> write_queue;

        Player(tcp::socket sock, checkmate::Color c)
            : socket(std::move(sock)), color(c) {}
    };

    void do_read(int idx) {
        auto self = shared_from_this();
        asio::async_read_until(
            players_[idx].socket,
            players_[idx].read_buf,
            '\n',
            [this, self, idx](const asio::error_code& ec, std::size_t /*bytes_transferred*/) {
                if (finished_) {
                    return;
                }
                if (ec) {
                    handle_disconnect(idx);
                    return;
                }

                std::istream is(&players_[idx].read_buf);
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

    void handle_command(int idx, std::string_view line) {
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

    void send(int idx, std::string_view msg) {
        if (finished_) {
            return;
        }
        std::string data(msg);
        data.push_back('\n');

        const bool write_in_progress = !players_[idx].write_queue.empty();
        players_[idx].write_queue.push_back(std::move(data));

        if (!write_in_progress) {
            do_write(idx);
        }
    }

    void broadcast(std::string_view msg) {
        send(0, msg);
        send(1, msg);
    }

    void do_write(int idx) {
        auto self = shared_from_this();
        asio::async_write(
            players_[idx].socket,
            asio::buffer(players_[idx].write_queue.front()),
            [this, self, idx](const asio::error_code& ec, std::size_t /*bytes_transferred*/) {
                if (ec) {
                    if (!finished_) {
                        handle_disconnect(idx);
                    }
                    return;
                }

                players_[idx].write_queue.pop_front();
                if (!players_[idx].write_queue.empty()) {
                    do_write(idx);
                }
            });
    }

    void handle_disconnect(int idx) {
        if (finished_) {
            return;
        }
        std::cout << "[Session " << id_ << "] Игрок " << (idx == 0 ? "Белые" : "Чёрные")
                  << " отключился.\n";
        const int opponent_idx = 1 - idx;
        send(opponent_idx, "OPPONENT_DISCONNECTED");
        finished_ = true;
        close_socket(players_[idx].socket);
    }
    
    void close_session() {
        finished_ = true;
    }
    

    int id_;
    bool finished_ = false;
    checkmate::Position pos_;
    Player players_[2];
};

class ChessServer {
public:
    ChessServer(asio::io_context& io, unsigned short port)
        : acceptor_(io, tcp::endpoint(tcp::v4(), port)) {
        std::cout << "[Server] Запущен на порту " << port << ". Ожидание игроков...\n";
        do_accept();
    }

private:
    void do_accept() {
        acceptor_.async_accept([this](const asio::error_code& ec, tcp::socket socket) {
            if (!ec) {
                handle_new_connection(std::move(socket));
            } else {
                std::cerr << "[Server] Ошибка accept: " << ec.message() << "\n";
            }
            do_accept();
        });
    }

    void handle_new_connection(tcp::socket socket) {
        asio::error_code ec;
        const auto endpoint = socket.remote_endpoint(ec);
        std::cout << "[Server] Подключился клиент: "
                  << (ec ? "unknown" : endpoint.address().to_string()) << "\n";

        if (!waiting_player_.has_value()) {
            waiting_player_.emplace(std::move(socket));
            // Можно отправить клиенту статус ожидания соперника
            std::string msg = "WAITING_OPPONENT\n";
            asio::write(*waiting_player_, asio::buffer(msg), ec);
            if (ec) {
                std::cout << "[Server] Ожидающий игрок отключился до начала партии.\n";
                waiting_player_.reset();
            }
        } else {
            tcp::socket white_sock = std::move(*waiting_player_);
            waiting_player_.reset();

            // Проверяем, не отвалился ли первый игрок, пока ждал второго
            if (!is_socket_alive(white_sock)) {
                std::cout << "[Server] Первый игрок отвалился, ставим нового в очередь.\n";
                handle_new_connection(std::move(socket));
                return;
            }

            auto session = std::make_shared<GameSession>(
                ++next_session_id_, std::move(white_sock), std::move(socket));
            session->start();
        }
    }

    static bool is_socket_alive(tcp::socket& sock) {
        asio::error_code ec;
        char buf[1];
        sock.non_blocking(true, ec);
        const std::size_t n = sock.receive(asio::buffer(buf), tcp::socket::message_peek, ec);
        sock.non_blocking(false, ec);
        return (ec == asio::error::would_block || ec == asio::error::try_again || n > 0);
    }

    tcp::acceptor acceptor_;
    std::optional<tcp::socket> waiting_player_;
    int next_session_id_ = 0;
};

} // namespace

int main(int argc, char* argv[]) {
    unsigned short port = 5555;
    if (argc > 1) {
        try {
            const int parsed = std::stoi(argv[1]);
            if (parsed < 1 || parsed > 65535) {
                std::cerr << "Порт должен быть в диапазоне 1..65535\n";
                return 1;
            }
            port = static_cast<unsigned short>(parsed);
        } catch (const std::exception&) {
            std::cerr << "Некорректный номер порта\n";
            return 1;
        }
    }

    try {
        asio::io_context io;
        ChessServer server(io, port);
        io.run();
    } catch (const std::exception& e) {
        std::cerr << "[Server Error] " << e.what() << "\n";
        return 1;
    }

    return 0;
}
