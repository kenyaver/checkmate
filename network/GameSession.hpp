#pragma once

#include "PlayerConnection.hpp"
#include "position.hpp"

#include <chrono>
#include <optional>
#include <string>
#include <string_view>

/**
 * @file GameSession.hpp
 * @brief Игровая сессия GameSession — проведение одной шахматной партии между двумя подключёнными игроками.
 */

namespace checkmate::net {

/**
 * @brief Параметры контроля времени партии (базовое время и добавление за ход).
 */
struct TimeControl {
    std::chrono::milliseconds base_time{std::chrono::minutes(5)}; ///< Базовое время на партию (по умолчанию 5 минут).
    std::chrono::milliseconds increment{std::chrono::seconds(0)}; ///< Инкремент, добавляемый к оставшемуся времени после хода (по умолчанию 0 с).
};

/**
 * @brief Управляет одной партией между двумя игроками: очерёдность ходов, часы, ничьи, сдача и завершение.
 * @details Наследуется от std::enable_shared_from_this, чтобы захватывать shared_ptr в асинхронных обработчиках
 * и гарантировать время жизни сессии до завершения всех операций Asio.
 * @note Все методы и обработчики вызываются внутри потока(ов) одного io_context без дополнительной синхронизации.
 */
class GameSession : public std::enable_shared_from_this<GameSession> {
public:
    /**
     * @brief Создаёт игровую сессию для двух подключённых игроков.
     * @param id Уникальный числовой идентификатор сессии (используется в логах).
     * @param white_conn Соединение игрока, играющего белыми (индекс 0).
     * @param black_conn Соединение игрока, играющего чёрными (индекс 1).
     * @param time_control Параметры контроля времени партии.
     * @param fen Начальная позиция в формате FEN; если строка пуста, используется Position::startFEN.
     * @throws std::invalid_argument Если переданный FEN некорректен (выбрасывается Position::set_from_fen).
     */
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

    /**
     * @brief Запускает партию: рассылает цвета, контроль времени, начальную позицию, сообщение START, включает часы и чтение команд.
     */
    void start();

private:
    /**
     * @brief Внутреннее состояние одного участника партии.
     */
    struct Player {
        std::unique_ptr<PlayerConnection> conn;  ///< Сетевое соединение игрока.
        checkmate::Color color;                  ///< Цвет фигур игрока (Color::White или Color::Black).
        std::chrono::milliseconds time_left;     ///< Оставшееся на часах время игрока.

        /**
         * @brief Инициализирует состояние участника с заданным соединением, цветом и стартовым временем.
         * @param c Соединение игрока.
         * @param col Цвет фигур игрока.
         * @param initial_time Стартовое время на часах (обычно TimeControl::base_time).
         */
        Player(std::unique_ptr<PlayerConnection> c, checkmate::Color col, std::chrono::milliseconds initial_time)
            : conn(std::move(c)), color(col), time_left(initial_time) {}
    };

    /**
     * @brief Запускает асинхронное чтение следующей строки команды от игрока.
     * @param idx Индекс игрока в массиве players_ (0 — белые, 1 — чёрные).
     */
    void do_read(int idx);

    /**
     * @brief Обрабатывает одну полученную от игрока команду протокола.
     * @details Поддерживает команды: PING, RESIGN, DRAW_OFFER, DRAW_ACCEPT, DRAW_DECLINE и MOVE <uci>.
     * @param idx Индекс игрока, приславшего команду (0 — белые, 1 — чёрные).
     * @param line Строка команды без символов перевода строки (\n и \r).
     */
    void handle_command(int idx, std::string_view line);

    /**
     * @brief Ставит одно сообщение в очередь отправки конкретному игроку (добавляя '\n') и запускает запись при необходимости.
     * @param idx Индекс получателя (0 — белые, 1 — чёрные).
     * @param msg Текст сообщения без символа новой строки.
     */
    void send(int idx, std::string_view msg);

    /**
     * @brief Отправляет одно и то же сообщение обоим игрокам.
     * @param msg Текст сообщения без символа новой строки.
     */
    void broadcast(std::string_view msg);

    /**
     * @brief Выполняет асинхронную запись очередного сообщения из очереди игрока в его сокет.
     * @param idx Индекс получателя (0 — белые, 1 — чёрные).
     */
    void do_write(int idx);

    /**
     * @brief Обрабатывает разрыв соединения одним из игроков: уведомляет соперника и закрывает сессию.
     * @param idx Индекс отключившегося игрока (0 — белые, 1 — чёрные).
     */
    void handle_disconnect(int idx);

    /**
     * @brief Помечает сессию завершённой и отменяет таймер хода (последующие обработчики становятся no-op).
     */
    void close_session();

    /**
     * @brief Запускает таймер на оставшееся время активного игрока и фиксирует начало хода.
     * @param active_idx Индекс игрока, чей сейчас ход (0 — белые, 1 — чёрные).
     */
    void start_turn_timer(int active_idx);

    /**
     * @brief Рассылает обоим игрокам сообщение "CLOCK <white_ms> <black_ms>" с текущим остатком времени в миллисекундах.
     */
    void broadcast_clock();

    int id_;                                    ///< Идентификатор сессии для логирования.
    bool finished_ = false;                     ///< Флаг завершения партии (все обработчики проверяют его перед действиями).
    TimeControl time_control_;                  ///< Параметры контроля времени (база и инкремент).
    asio::steady_timer timer_;                  ///< Таймер на истечение времени хода текущей активной стороны.
    std::chrono::steady_clock::time_point turn_started_at_; ///< Момент начала текущего хода по монотонным часам.
    std::uint64_t turn_token_ = 0;              ///< Поколение таймера: защищает от обработки устаревших (отменённых) срабатываний timer_.
    std::optional<int> draw_offered_by_;        ///< Индекс игрока, предложившего ничью (std::nullopt, если активного предложения нет).
    std::string initial_fen_;                   ///< Начальная FEN позиция партии (отправляется клиентам при старте).

    checkmate::Position pos_;                   ///< Текущая шахматная позиция партии.
    Player players_[2];                         ///< Участники партии: players_[0] — белые, players_[1] — чёрные.
};

} // namespace checkmate::net
