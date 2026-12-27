#pragma once

#include "GameSession.hpp"
#include "PlayerConnection.hpp"

#include <asio.hpp>

#include <iostream>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>

namespace checkmate::net {

class ChessServer {
public:
    ChessServer(asio::io_context& io, unsigned short port, TimeControl time_control = {})
        : acceptor_(io, tcp::endpoint(tcp::v4(), port)),
          time_control_(time_control) {
        std::cout << "[Server] Запущен на порту " << port
                  << " (контроль: " << (time_control_.base_time.count() / 1000) << "+"
                  << (time_control_.increment.count() / 1000) << "). Ожидание игроков...\n";
        do_accept();
    }

    unsigned short port() const { return acceptor_.local_endpoint().port(); }

    void stop() {
        asio::error_code ec;
        [[maybe_unused]] auto r = acceptor_.close(ec);
    }

private:
    struct WaitingPlayer {
        std::unique_ptr<PlayerConnection> conn;
        bool matched = false;

        explicit WaitingPlayer(tcp::socket sock)
            : conn(std::make_unique<PlayerConnection>(std::move(sock))) {}
    };

    struct PrivateRoom {
        std::shared_ptr<WaitingPlayer> host;
        std::string fen;
    };

    void do_accept();
    void handle_new_connection(tcp::socket socket);
    void send_to_waiting(const std::shared_ptr<WaitingPlayer>& waiter, std::string_view msg);
    void write_to_waiting(const std::shared_ptr<WaitingPlayer>& waiter);
    void read_from_waiting(const std::shared_ptr<WaitingPlayer>& waiter);
    void drop_waiting_player(const std::shared_ptr<WaitingPlayer>& waiter);

    void start_session(const std::shared_ptr<WaitingPlayer>& white_waiter,
                       const std::shared_ptr<WaitingPlayer>& black_waiter,
                       std::string fen);
    std::string generate_room_code();

    tcp::acceptor acceptor_;
    TimeControl time_control_;
    std::shared_ptr<WaitingPlayer> waiting_player_;
    std::unordered_map<std::string, PrivateRoom> rooms_;
    int next_session_id_ = 0;
};

} // namespace checkmate::net
