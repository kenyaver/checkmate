#pragma once

#include "position.hpp"
#include "movegen.hpp"

#include <asio.hpp>

#include <iostream>
#include <string_view>
#include <deque>

namespace checkmate::net {

using asio::ip::tcp;

constexpr std::size_t kMaxLineLength = 512;

void close_socket(tcp::socket& sock);

std::string status_to_string(checkmate::GameStatus status, checkmate::Color side_to_move);

struct PlayerConnection {
    tcp::socket socket;
    asio::streambuf read_buf{kMaxLineLength};
    std::deque<std::string> write_queue;

    explicit PlayerConnection(tcp::socket sock) : socket(std::move(sock)) {}
};

class GameSession : public std::enable_shared_from_this<GameSession> {
    public:
    GameSession(int id, std::unique_ptr<PlayerConnection> white_conn, std::unique_ptr<PlayerConnection> black_conn)
    : id_(id),
      players_{Player{std::move(white_conn), checkmate::Color::White},
               Player{std::move(black_conn), checkmate::Color::Black}} {}
    
    void start();
    
    private:
    struct Player {
        std::unique_ptr<PlayerConnection> conn;
        checkmate::Color color;

        Player(std::unique_ptr<PlayerConnection> c, checkmate::Color col)
            : conn(std::move(c)), color(col) {}
    };

    void do_read(int idx);
    void handle_command(int idx, std::string_view line);
    void send(int idx, std::string_view msg);
    void broadcast(std::string_view msg);
    void do_write(int idx);
    void handle_disconnect(int idx);
    void close_session();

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

    unsigned short port() const { return acceptor_.local_endpoint().port(); }

    void stop() { asio::error_code ec; [[maybe_unused]] auto r = acceptor_.close(ec); }

private:
    struct WaitingPlayer {
        std::unique_ptr<PlayerConnection> conn;
        bool matched = false;

        explicit WaitingPlayer(tcp::socket sock)
            : conn(std::make_unique<PlayerConnection>(std::move(sock))) {}
    };

    void do_accept();
    void handle_new_connection(tcp::socket socket);
    void send_to_waiting(const std::shared_ptr<WaitingPlayer>& waiter, std::string_view msg);
    void write_to_waiting(const std::shared_ptr<WaitingPlayer>& waiter);
    void read_from_waiting(const std::shared_ptr<WaitingPlayer>& waiter);
    void drop_waiting_player(const std::shared_ptr<WaitingPlayer>& waiter);

    tcp::acceptor acceptor_;
    std::shared_ptr<WaitingPlayer> waiting_player_;
    int next_session_id_ = 0;

};

} // namespace checkmate::net
