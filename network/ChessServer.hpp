#pragma once

#include "GameSession.hpp"
#include "PlayerConnection.hpp"

#include <asio.hpp>

#include <iostream>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>

/**
 * @file ChessServer.hpp
 * @brief TCP-сервер ChessServer: приём подключений, лобби быстрых матчей, приватные комнаты и создание игровых сессий.
 */

namespace checkmate::net {

/**
 * @brief Асинхронный шахматный сервер поверх standalone Asio (IPv4).
 * @details Принимает построчные текстовые команды от клиентов до начала партии:
 * - "PING" -> отвечает "PONG";
 * - "QUICK_MATCH" -> встаёт в очередь ожидания ("WAITING_OPPONENT") или сразу создаёт партию со вторым игроком;
 * - "CREATE [FEN]" -> создаёт приватную комнату ("ROOM_CREATED <код>" либо "INVALID_FEN");
 * - "JOIN <код>" -> входит в приватную комнату по коду ("ROOM_NOT_FOUND" при ошибке).
 * После сопоставления игроков управление передаётся новому объекту GameSession.
 * @note Все обработчики выполняются в рамках io_context и не требуют внутренних мьютексов.
 */
class ChessServer {
public:
    /**
     * @brief Создаёт сервер, привязывает acceptor к TCP-порту IPv4 и сразу начинает асинхронный приём клиентов.
     * @param io Ссылка на io_context, в котором будет выполняться сервер.
     * @param port Порт для прослушивания (0 — ОС выбирает свободный порт автоматически).
     * @param time_control Контроль времени для всех создаваемых партий (по умолчанию 5+0).
     * @throws asio::system_error Если не удалось открыть или привязать слушающий сокет к порту.
     */
    ChessServer(asio::io_context& io, unsigned short port, TimeControl time_control = {})
        : acceptor_(io, tcp::endpoint(tcp::v4(), port)),
          time_control_(time_control) {
        std::cout << "[Server] Запущен на порту " << port
                  << " (контроль: " << (time_control_.base_time.count() / 1000) << "+"
                  << (time_control_.increment.count() / 1000) << "). Ожидание игроков...\n";
        do_accept();
    }

    /**
     * @brief Возвращает фактический порт, на котором слушает сервер.
     * @return Номер локального порта acceptor-а (полезно при передаче порта 0 в конструктор).
     */
    unsigned short port() const { return acceptor_.local_endpoint().port(); }

    /**
     * @brief Останавливает приём новых подключений, закрывая acceptor.
     * @note Уже созданные игровые сессии при этом не разрываются принудительно.
     */
    void stop() {
        asio::error_code ec;
        [[maybe_unused]] auto r = acceptor_.close(ec);
    }

private:
    /**
     * @brief Игрок, подключившийся к серверу, но ещё не распределённый в игровую сессию.
     */
    struct WaitingPlayer {
        std::unique_ptr<PlayerConnection> conn; ///< Сетевое соединение ожидающего игрока.
        bool matched = false;                   ///< Флаг того, что игрок уже передан в GameSession (его обработчики в лобби отключаются).

        /**
         * @brief Создаёт ожидающего игрока из принятого TCP-сокета.
         * @param sock Принятый сокет клиента (передаётся во владение).
         */
        explicit WaitingPlayer(tcp::socket sock)
            : conn(std::make_unique<PlayerConnection>(std::move(sock))) {}
    };

    /**
     * @brief Приватная комната, ожидающая второго игрока по коду доступа.
     */
    struct PrivateRoom {
        std::shared_ptr<WaitingPlayer> host; ///< Создатель комнаты (будущие белые).
        std::string fen;                    ///< Начальная позиция партии в формате FEN.
    };

    /**
     * @brief Запускает асинхронное ожидание следующего входящего TCP-подключения.
     */
    void do_accept();

    /**
     * @brief Обрабатывает новое TCP-подключение: логирует адрес клиента и начинает чтение команд лобби.
     * @param socket Новый принятый сокет клиента.
     */
    void handle_new_connection(tcp::socket socket);

    /**
     * @brief Ставит сообщение в очередь отправки игроку в лобби (если он ещё не передан в сессию).
     * @param waiter Ожидающий игрок — получатель сообщения.
     * @param msg Текст сообщения без символа новой строки ('\n' добавляется автоматически).
     */
    void send_to_waiting(const std::shared_ptr<WaitingPlayer>& waiter, std::string_view msg);

    /**
     * @brief Асинхронно записывает очередное сообщение из write_queue игрока в лобби в сокет.
     * @param waiter Ожидающий игрок, которому отправляется очередь.
     */
    void write_to_waiting(const std::shared_ptr<WaitingPlayer>& waiter);

    /**
     * @brief Асинхронно читает и обрабатывает команды лобби от ожидающего игрока.
     * @param waiter Ожидающий игрок, от которого читаются строки протокола.
     */
    void read_from_waiting(const std::shared_ptr<WaitingPlayer>& waiter);

    /**
     * @brief Удаляет отключившегося игрока из очереди быстрого матча и/или созданных им комнат и закрывает его сокет.
     * @param waiter Отключившийся (или получивший ошибку сокета) ожидающий игрок.
     */
    void drop_waiting_player(const std::shared_ptr<WaitingPlayer>& waiter);

    /**
     * @brief Создаёт и запускает GameSession для двух сопоставленных игроков.
     * @param white_waiter Игрок, который получит белый цвет (первый в очереди или хост комнаты).
     * @param black_waiter Игрок, который получит чёрный цвет.
     * @param fen Начальная позиция партии в формате FEN.
     */
    void start_session(const std::shared_ptr<WaitingPlayer>& white_waiter,
                       const std::shared_ptr<WaitingPlayer>& black_waiter,
                       std::string fen);

    /**
     * @brief Генерирует уникальный 6-символьный код приватной комнаты.
     * @details Использует алфавит латинских заглавных букв и цифр без визуально неоднозначных символов (I, O, 0, 1).
     * @return Строка длины 6, отсутствующая среди кодов уже существующих в rooms_ комнат.
     */
    std::string generate_room_code();

    tcp::acceptor acceptor_;                            ///< Слушающий сокет сервера для приёма входящих TCP-подключений.
    TimeControl time_control_;                          ///< Контроль времени, применяемый к создаваемым партиям.
    std::shared_ptr<WaitingPlayer> waiting_player_;     ///< Игрок в очереди быстрого матча (QUICK_MATCH), ожидающий соперника.
    std::unordered_map<std::string, PrivateRoom> rooms_; ///< Активные приватные комнаты по их 6-символьным кодам.
    int next_session_id_ = 0;                           ///< Счётчик для присвоения монотонных идентификаторов новым сессиям.
};

} // namespace checkmate::net
