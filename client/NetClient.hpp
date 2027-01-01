#pragma once

#include "common.hpp"
#include <asio.hpp>
#include <atomic>
#include <mutex>
#include <optional>
#include <queue>
#include <string>
#include <thread>

/**
 * @file NetClient.hpp
 * @brief Асинхронный сетевой клиент NetClient для обмена строковыми сообщениями с сервером в фоновом потоке.
 */

namespace checkmate::client {

/**
 * @brief Сетевой клиент на базе Asio с фоновым потоком чтения и потокобезопасной очередью входящих сообщений.
 * @details Все сетевые операции выполняются в отдельном потоке net_thread_ через asio::io_context.
 * Поток GUI забирает уже готовые строки без блокировки через poll_message() и ставит сообщения на отправку через send_line().
 * При разрыве соединения в очередь автоматически помещается сообщение "DISCONNECTED" (однократно).
 * @note Один экземпляр NetClient рассчитан на один сеанс connect()/disconnect(): после disconnect() io_context_ останавливается.
 */
class NetClient {
public:
    /**
     * @brief Конструктор: инициализирует TCP-сокет поверх внутреннего io_context_ (подключение ещё не выполняется).
     */
    NetClient();

    /**
     * @brief Деструктор: гарантированно закрывает соединение и дожидается завершения фонового потока (вызывает disconnect()).
     */
    ~NetClient();

    /**
     * @brief Подключается к серверу по адресу и порту и запускает фоновый поток чтения.
     * @param host Имя хоста или IP-адрес сервера (например, "127.0.0.1").
     * @param port Номер порта сервера в виде строки (например, "5555").
     * @throws asio::system_error При ошибке разрешения имени (resolve) или установления TCP-соединения (connect).
     */
    void connect(const std::string& host, const std::string& port);

    /**
     * @brief Отключается от сервера, закрывает сокет и ожидает (join) завершения сетевого потока.
     * @details Повторный или одновременный вызов безопасен благодаря атомарному флагу connected_.
     */
    void disconnect();

    /**
     * @brief Асинхронно (через asio::post) ставит строку в очередь на отправку серверу.
     * @param line Сообщение без завершающего символа '\n' (например, "MOVE e2e4"); перевод строки добавляется автоматически.
     * @note Если клиент в данный момент не подключён (connected_ == false), вызов игнорируется. Ошибка записи помещает в очередь сообщение "ERROR ...".
     */
    void send_line(const std::string& line);

    /**
     * @brief Забирает одно следующее сообщение от сервера без блокировки (предназначено для вызова из главного потока GUI).
     * @return Очередная строка из входящей очереди (без символов '\r' и '\n') или std::nullopt, если очередь пуста.
     */
    std::optional<std::string> poll_message();

    /**
     * @brief Проверяет, установлено ли в данный момент соединение с сервером.
     * @return true, если флаг connected_ установлен, иначе false.
     */
    bool is_connected() const { return connected_; }

private:
    /**
     * @brief Рекурсивно планирует асинхронное чтение строки до символа '\n' в read_buf_.
     * @details Принятая строка очищается от '\r' и помещается в incoming_messages_; при ошибке сокета выставляется флаг отключения и пушится "DISCONNECTED".
     */
    void do_read();

    /**
     * @brief Потокобезопасно добавляет сообщение в очередь входящих сообщений.
     * @param msg Строка сообщения (перемещается в очередь).
     */
    void push_message(std::string msg);

    asio::io_context io_context_;           ///< Контекст ввода-вывода Asio для сетевых операций клиента.
    asio::ip::tcp::socket socket_;          ///< TCP-сокет соединения с сервером.
    asio::streambuf read_buf_;              ///< Буфер накопления входящих байт до разделителя '\n'.
    std::thread net_thread_;                ///< Фоновый поток, выполняющий io_context_.run().

    std::mutex queue_mutex_;                ///< Мьютекс для синхронизации доступа к очереди incoming_messages_.
    std::queue<std::string> incoming_messages_; ///< Очередь принятых от сервера строк для потребления из потока GUI.
    std::atomic<bool> connected_{false};    ///< Атомарный флаг текущего состояния подключения.
};

} // namespace checkmate::client
