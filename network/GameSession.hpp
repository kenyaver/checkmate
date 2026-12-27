#pragma once

#include "PlayerConnection.hpp"
#include "position.hpp"

#include <chrono>
#include <optional>
#include <string>
#include <string_view>

namespace checkmate::net {

struct TimeControl {
    std::chrono::milliseconds base_time{std::chrono::minutes(5)};
    std::chrono::milliseconds increment{std::chrono::seconds(0)};
};

class GameSession : public std::enable_shared_from_this<GameSession> {
public:
    GameSession(int id,
                std::unique_ptr<PlayerConnection> white_conn,
                std::unique_ptr<PlayerConnection> black_conn,
                TimeControl time_control = {},
                std::string fen = std::string(Position::startFEN))
        : id_(id),
          time_control_(time_control),
          timer_(white_conn->socket.get_executor()),
          initial_fen_(fen.empty() ? std::string(Position::startFEN) : std::move(fen)),
          players_{Player{std::move(white_conn), checkmate::Color::White, time_control.base_time},
                   Player{std::move(black_conn), checkmate::Color::Black, time_control.base_time}} {
        pos_.set_from_fen(initial_fen_);
    }

    void start();

private:
    struct Player {
        std::unique_ptr<PlayerConnection> conn;
        checkmate::Color color;
        std::chrono::milliseconds time_left;

        Player(std::unique_ptr<PlayerConnection> c, checkmate::Color col, std::chrono::milliseconds initial_time)
            : conn(std::move(c)), color(col), time_left(initial_time) {}
    };

    void do_read(int idx);
    void handle_command(int idx, std::string_view line);
    void send(int idx, std::string_view msg);
    void broadcast(std::string_view msg);
    void do_write(int idx);
    void handle_disconnect(int idx);
    void close_session();

    void start_turn_timer(int active_idx);
    void broadcast_clock();

    int id_;
    bool finished_ = false;
    TimeControl time_control_;
    asio::steady_timer timer_;
    std::chrono::steady_clock::time_point turn_started_at_;
    std::uint64_t turn_token_ = 0;
    std::optional<int> draw_offered_by_;
    std::string initial_fen_;

    checkmate::Position pos_;
    Player players_[2];
};

} // namespace checkmate::net
