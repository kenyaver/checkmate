#pragma once

#include "position.hpp"
#include "PlayerConnection.hpp"

#include <string_view>

namespace checkmate::net {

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

} // checkmate::net