#pragma once
#include <asio.hpp>
#include <deque>

/**
 * @file PlayerConnection.hpp
 * @brief Структура PlayerConnection — низкоуровневое состояние TCP-соединения одного клиента.
 */

/// @brief Максимальная длина одной принимаемой строки протокола в байтах (ограничение размера буфера чтения).
constexpr std::size_t kMaxLineLength = 512;

using asio::ip::tcp;

namespace checkmate::net {

/**
 * @brief Хранит сокет клиента, буфер входящих данных и очередь исходящих сообщений.
 * @details Очередь write_queue обеспечивает последовательную асинхронную отправку сообщений без наложения write-операций.
 */
struct PlayerConnection {
    tcp::socket socket;                     ///< TCP-сокет соединения с клиентом.
    asio::streambuf read_buf{kMaxLineLength}; ///< Буфер для чтения строк с разделителем '\n' (максимум kMaxLineLength байт).
    std::deque<std::string> write_queue;    ///< Очередь строк на отправку (включая завершающий '\n' у каждого сообщения).

    /**
     * @brief Создаёт соединение, перехватывая владение переданным сокетом.
     * @param sock Уже подключённый TCP-сокет, перемещаемый внутрь структуры.
     */
    explicit PlayerConnection(tcp::socket sock) : socket(std::move(sock)) {}
};

} // namespace checkmate::net