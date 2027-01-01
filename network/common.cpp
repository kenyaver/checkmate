/**
 * @file common.cpp
 * @brief Реализация общих сетевых утилит (close_socket, status_to_string).
 * @details Doxygen-документация функций находится в common.hpp.
 */

#include "common.hpp"
#include "movegen.hpp"

#include <string>

namespace checkmate::net {

using asio::ip::tcp;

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

}; // checkmate::net