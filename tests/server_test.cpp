#include "ChessServer.hpp"
#include "ServerConfig.hpp"

#include <asio.hpp>
#include <gtest/gtest.h>

#include <array>
#include <chrono>
#include <cstdlib>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>
#include <utility>

using asio::ip::tcp;

/**
 * @file server_test.cpp
 * @brief Интеграционные GoogleTest-тесты сетевого сервера (лобби, партии, приватные комнаты, ничьи, часы) и конфигурации ServerConfig.
 */

namespace {

/**
 * @brief Синхронный TCP-клиент для тестирования серверного протокола поверх localhost.
 */
class TestClient {
public:
    /**
     * @brief Создаёт клиентский сокет и синхронно подключается к серверу на 127.0.0.1 указанного порта.
     * @param io Ссылка на io_context клиентского сокета.
     * @param port Порт, на котором слушает тестируемый сервер.
     */
    TestClient(asio::io_context& io, unsigned short port) : socket_(io) {
        socket_.connect(tcp::endpoint(asio::ip::make_address("127.0.0.1"), port));
    }

    /**
     * @brief Синхронно отправляет строку на сервер, добавляя символ новой строки '\n'.
     * @param msg Текст команды без символа перевода строки.
     */
    void send(std::string_view msg) {
        std::string data(msg);
        data.push_back('\n');
        asio::write(socket_, asio::buffer(data));
    }

    /**
     * @brief Синхронно читает из сокета одну строку до символа '\n' (убирает завершающий '\r').
     * @return Принятая строка без символов перевода строки.
     */
    std::string recv() {
        asio::read_until(socket_, buf_, '\n');
        std::istream is(&buf_);
        std::string line;
        std::getline(is, line);
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        return line;
    }

    /**
     * @brief Читает очередное сообщение и проверяет, что это сообщение "CLOCK <white_ms> <black_ms>".
     * @return Пару значений {время белых, время чёрных} в миллисекундах.
     */
    std::pair<long long, long long> recv_clock() {
        const std::string line = recv();
        EXPECT_EQ(line.rfind("CLOCK ", 0), std::size_t{0}) << "Ожидалось сообщение CLOCK, получено: " << line;
        std::istringstream iss(line.substr(6));
        long long w_ms = -1;
        long long b_ms = -1;
        iss >> w_ms >> b_ms;
        return {w_ms, b_ms};
    }

    /**
     * @brief Закрывает клиентский сокет (shutdown + close), игнорируя ошибки закрытия.
     */
    void close() {
        asio::error_code ec;
        [[maybe_unused]] const auto s_ec = socket_.shutdown(tcp::socket::shutdown_both, ec);
        [[maybe_unused]] const auto c_ec = socket_.close(ec);
    }

private:
    tcp::socket socket_;    ///< Клиентский TCP-сокет.
    asio::streambuf buf_;   ///< Буфер для накопления читаемых строк.
};

/**
 * @brief Проверяет стартовую последовательность сообщений сервера сразу у двух подключённых клиентов.
 * @details Ожидает у белых "WELCOME white", у чёрных "WELCOME black", затем TIME_CONTROL, POSITION и START у обоих.
 * @param white Клиент, играющий белыми.
 * @param black Клиент, играющий чёрными.
 * @param expected_tc Ожидаемая строка TIME_CONTROL (по умолчанию "TIME_CONTROL 300000 0").
 * @param expected_fen Ожидаемая строка начального FEN (по умолчанию Position::startFEN).
 */
void expect_game_start(TestClient& white,
                       TestClient& black,
                       std::string_view expected_tc = "TIME_CONTROL 300000 0",
                       std::string_view expected_fen = std::string(checkmate::Position::startFEN)) {
    EXPECT_EQ(white.recv(), "WELCOME white");
    EXPECT_EQ(black.recv(), "WELCOME black");
    EXPECT_EQ(white.recv(), expected_tc);
    EXPECT_EQ(black.recv(), expected_tc);
    EXPECT_EQ(white.recv(), "POSITION " + std::string(expected_fen));
    EXPECT_EQ(black.recv(), "POSITION " + std::string(expected_fen));
    EXPECT_EQ(white.recv(), "START");
    EXPECT_EQ(black.recv(), "START");
}

/**
 * @brief Тестовая fixture GoogleTest: поднимает отдельный ChessServer на свободном порту (0) в отдельном потоке перед каждым тестом.
 */
class ServerTest : public ::testing::Test {
protected:
    /**
     * @brief Запускает сервер на случайном свободном порту и поток с server_io_.run() перед каждым тестом.
     */
    void SetUp() override {
        server_ = std::make_unique<checkmate::net::ChessServer>(server_io_, 0);
        port_ = server_->port();
        server_thread_ = std::thread([this]() { server_io_.run(); });
    }

    /**
     * @brief Останавливает сервер и io_context, дожидается завершения серверного потока после каждого теста.
     */
    void TearDown() override {
        server_->stop();
        server_io_.stop();
        if (server_thread_.joinable()) {
            server_thread_.join();
        }
    }

    asio::io_context server_io_;                     ///< Контекст ввода-вывода сервера.
    std::unique_ptr<checkmate::net::ChessServer> server_; ///< Экземпляр тестируемого сервера.
    unsigned short port_ = 0;                        ///< Фактический порт, выбранный ОС для сервера.
    std::thread server_thread_;                      ///< Поток, в котором крутится server_io_.run().
};

/// @brief Проверяет QUICK_MATCH, ответ на PING (PONG) и то, что отключение первого ожидающего игрока очищает очередь лобби.
TEST_F(ServerTest, LobbyPingAndDisconnectBeforeMatch) {
    asio::io_context client_io;

    TestClient first(client_io, port_);
    first.send("QUICK_MATCH");
    EXPECT_EQ(first.recv(), "WAITING_OPPONENT");

    first.send("PING");
    EXPECT_EQ(first.recv(), "PONG");

    // Первый игрок отключается до прихода второго
    first.close();

    // Небольшая пауза, чтобы сервер успел обработать разрыв в очереди
    std::this_thread::sleep_for(std::chrono::milliseconds(20));

    // Следующий подключившийся снова должен стать первым (белыми)
    TestClient next_first(client_io, port_);
    next_first.send("QUICK_MATCH");
    EXPECT_EQ(next_first.recv(), "WAITING_OPPONENT");

    TestClient second(client_io, port_);
    second.send("QUICK_MATCH");
    expect_game_start(next_first, second);
}

/// @brief Проверяет валидацию ходов (NOT_YOUR_TURN, INVALID для неверной команды и нелегального хода) и завершение партии детским матом.
TEST_F(ServerTest, ValidationAndFoolsMate) {
    asio::io_context client_io;
    TestClient white(client_io, port_);
    white.send("QUICK_MATCH");
    EXPECT_EQ(white.recv(), "WAITING_OPPONENT");

    TestClient black(client_io, port_);
    black.send("QUICK_MATCH");
    expect_game_start(white, black);

    // Ход не в свою очередь
    black.send("MOVE e7e5");
    EXPECT_EQ(black.recv(), "NOT_YOUR_TURN");

    // Неизвестная команда и нелегальный ход
    white.send("UNKNOWN_CMD");
    EXPECT_EQ(white.recv(), "INVALID");
    white.send("MOVE e2e5");
    EXPECT_EQ(white.recv(), "INVALID");

    // Детский мат: 1. e4 e5 2. Qh5 Nc6 3. Bc4 Nf6?? 4. Qxf7#
    constexpr std::array<std::string_view, 7> moves = {
        "e2e4", "e7e5", "d1h5", "b8c6", "f1c4", "g8f6", "h5f7"};

    for (std::size_t i = 0; i < moves.size(); ++i) {
        TestClient& active = (i % 2 == 0) ? white : black;
        const std::string cmd = "MOVE " + std::string(moves[i]);
        active.send(cmd);
        EXPECT_EQ(white.recv(), cmd);
        EXPECT_EQ(black.recv(), cmd);
        white.recv_clock();
        black.recv_clock();
    }

    EXPECT_EQ(white.recv(), "GAME_OVER checkmate_white");
    EXPECT_EQ(black.recv(), "GAME_OVER checkmate_white");
}

/// @brief Проверяет завершение партии по команде RESIGN и при разрыве соединения соперником во время партии.
TEST_F(ServerTest, ResignAndMidGameDisconnect) {
    asio::io_context client_io;

    // 1. Проверка сдачи (чёрные сдаются во время хода белых)
    {
        TestClient white(client_io, port_);
        white.send("QUICK_MATCH");
        EXPECT_EQ(white.recv(), "WAITING_OPPONENT");

        TestClient black(client_io, port_);
        black.send("QUICK_MATCH");
        expect_game_start(white, black);

        black.send("RESIGN");
        EXPECT_EQ(white.recv(), "GAME_OVER resign_white");
        EXPECT_EQ(black.recv(), "GAME_OVER resign_white");
    }

    // 2. Проверка разрыва соединения во время партии
    {
        TestClient white(client_io, port_);
        white.send("QUICK_MATCH");
        EXPECT_EQ(white.recv(), "WAITING_OPPONENT");

        TestClient black(client_io, port_);
        black.send("QUICK_MATCH");
        expect_game_start(white, black);

        white.close();
        EXPECT_EQ(black.recv(), "OPPONENT_DISCONNECTED");
    }
}

/// @brief Проверяет создание приватной комнаты (CREATE) с невалидным и валидным кастомным FEN, вход по коду (JOIN), защиту от повторного входа и мат в 1 ход.
TEST_F(ServerTest, PrivateRoomsAndCustomFen) {
    asio::io_context client_io;

    TestClient host(client_io, port_);
    TestClient guest(client_io, port_);

    // Попытка создать комнату с битым FEN
    host.send("CREATE invalid_fen_string");
    EXPECT_EQ(host.recv(), "INVALID_FEN");

    // Валидный FEN: ход чёрных, чёрный ферзь ставит мат в 1 ход (Qh4#)
    constexpr std::string_view custom_fen =
        "rnbqkbnr/pppp1ppp/8/4p3/6P1/5P2/PPPPP2P/RNBQKBNR b KQkq - 0 2";
    host.send("CREATE " + std::string(custom_fen));

    const std::string created_resp = host.recv();
    ASSERT_EQ(created_resp.rfind("ROOM_CREATED ", 0), std::size_t{0});
    const std::string room_code = created_resp.substr(13);
    EXPECT_EQ(room_code.size(), std::size_t{6});

    // Попытка зайти по неверному коду
    guest.send("JOIN WRONG1");
    EXPECT_EQ(guest.recv(), "ROOM_NOT_FOUND");

    // Вход по корректному коду
    guest.send("JOIN " + room_code);
    expect_game_start(host, guest, "TIME_CONTROL 300000 0", custom_fen);

    // Повторный вход в уже занятую комнату невозможен
    TestClient outsider(client_io, port_);
    outsider.send("JOIN " + room_code);
    EXPECT_EQ(outsider.recv(), "ROOM_NOT_FOUND");

    // Согласно FEN сейчас ход чёрных (guest)
    host.send("MOVE e2e3");
    EXPECT_EQ(host.recv(), "NOT_YOUR_TURN");

    guest.send("MOVE d8h4");
    EXPECT_EQ(host.recv(), "MOVE d8h4");
    EXPECT_EQ(guest.recv(), "MOVE d8h4");
    host.recv_clock();
    guest.recv_clock();

    EXPECT_EQ(host.recv(), "GAME_OVER checkmate_black");
    EXPECT_EQ(guest.recv(), "GAME_OVER checkmate_black");
}

/// @brief Проверяет жизненный цикл предложения ничьей: DRAW_ACCEPT без оффера, DRAW_OFFER / DRAW_DECLINE, сброс оффера ходом и принятие ничьей.
TEST_F(ServerTest, DrawOfferAcceptDeclineAndResetOnMove) {
    asio::io_context client_io;

    TestClient white(client_io, port_);
    white.send("QUICK_MATCH");
    EXPECT_EQ(white.recv(), "WAITING_OPPONENT");

    TestClient black(client_io, port_);
    black.send("QUICK_MATCH");
    expect_game_start(white, black);

    // Принять ничью без предложения нельзя
    black.send("DRAW_ACCEPT");
    EXPECT_EQ(black.recv(), "INVALID");

    // Белые предлагают ничью -> чёрные отклоняют
    white.send("DRAW_OFFER");
    EXPECT_EQ(black.recv(), "DRAW_OFFERED");

    black.send("DRAW_DECLINE");
    EXPECT_EQ(white.recv(), "DRAW_DECLINED");

    // Белые снова предлагают ничью, но затем делают ход -> предложение сгорает
    white.send("DRAW_OFFER");
    EXPECT_EQ(black.recv(), "DRAW_OFFERED");

    white.send("MOVE e2e4");
    EXPECT_EQ(white.recv(), "MOVE e2e4");
    EXPECT_EQ(black.recv(), "MOVE e2e4");
    white.recv_clock();
    black.recv_clock();

    black.send("DRAW_ACCEPT");
    EXPECT_EQ(black.recv(), "INVALID");

    // Чёрные предлагают ничью -> белые принимают -> партия завершается ничьёй
    black.send("DRAW_OFFER");
    EXPECT_EQ(white.recv(), "DRAW_OFFERED");

    white.send("DRAW_ACCEPT");
    EXPECT_EQ(white.recv(), "GAME_OVER draw_agreement");
    EXPECT_EQ(black.recv(), "GAME_OVER draw_agreement");
}

/// @brief Проверяет работу шахматных часов: начисление инкремента за сделанный ход и поражение по времени (timeout_black / timeout_white).
TEST(ChessClockTest, TimeoutAndIncrement) {
    asio::io_context io;
    checkmate::net::TimeControl tc{
        std::chrono::milliseconds(120),
        std::chrono::milliseconds(80)
    };
    checkmate::net::ChessServer server(io, 0, tc);
    const unsigned short port = server.port();
    std::thread server_thread([&io]() { io.run(); });

    asio::io_context client_io;

    // 1. Белые делают ход, получают инкремент, затем чёрные просрочивают время
    {
        TestClient white(client_io, port);
        white.send("QUICK_MATCH");
        EXPECT_EQ(white.recv(), "WAITING_OPPONENT");

        TestClient black(client_io, port);
        black.send("QUICK_MATCH");
        expect_game_start(white, black, "TIME_CONTROL 120 80");

        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        white.send("MOVE e2e4");

        EXPECT_EQ(white.recv(), "MOVE e2e4");
        EXPECT_EQ(black.recv(), "MOVE e2e4");

        const auto [w_ms, b_ms] = white.recv_clock();
        black.recv_clock();
        EXPECT_GT(w_ms, 120);
        EXPECT_EQ(b_ms, 120);

        const auto [w_final, b_final] = black.recv_clock();
        white.recv_clock();
        EXPECT_EQ(b_final, 0);
EXPECT_EQ(w_final, w_ms);
EXPECT_EQ(white.recv(), "GAME_OVER timeout_black");
EXPECT_EQ(black.recv(), "GAME_OVER timeout_black");
}
// 2. Белые сразу просрочивают время на первом ходе
{
TestClient white(client_io, port);
white.send("QUICK_MATCH");
EXPECT_EQ(white.recv(), "WAITING_OPPONENT");
TestClient black(client_io, port);
black.send("QUICK_MATCH");
expect_game_start(white, black, "TIME_CONTROL 120 80");
const auto [w_final, b_final] = white.recv_clock();
black.recv_clock();
EXPECT_EQ(w_final, 0);
EXPECT_EQ(b_final, 120);
EXPECT_EQ(white.recv(), "GAME_OVER timeout_white");
EXPECT_EQ(black.recv(), "GAME_OVER timeout_white");
}
server.stop();
io.stop();
if (server_thread.joinable()) {
server_thread.join();
}
}
/// @brief Проверяет парсинг строк контроля времени ("3+2", "10", невалидные значения) и чтение конфигурации из переменных окружения CHESS_PORT и CHESS_TIME.
TEST(ServerConfigTest, ParseTimeControlAndEnv) {
using checkmate::net::ServerConfig;
const auto blitz = ServerConfig::parse_time_control("3+2");
ASSERT_TRUE(blitz.has_value());
EXPECT_EQ(blitz->base_time, std::chrono::minutes(3));
EXPECT_EQ(blitz->increment, std::chrono::seconds(2));
const auto no_inc = ServerConfig::parse_time_control("10");
ASSERT_TRUE(no_inc.has_value());
EXPECT_EQ(no_inc->base_time, std::chrono::minutes(10));
EXPECT_EQ(no_inc->increment, std::chrono::seconds(0));
EXPECT_FALSE(ServerConfig::parse_time_control("0+5").has_value());
EXPECT_FALSE(ServerConfig::parse_time_control("5+-1").has_value());
EXPECT_FALSE(ServerConfig::parse_time_control("abc").has_value());
EXPECT_FALSE(ServerConfig::parse_time_control("").has_value());
setenv("CHESS_PORT", "7777", 1);
setenv("CHESS_TIME", "15+10", 1);
const auto cfg = ServerConfig::from_env();
ASSERT_TRUE(cfg.has_value());
EXPECT_EQ(cfg->port, 7777);
EXPECT_EQ(cfg->time_control.base_time, std::chrono::minutes(15));
EXPECT_EQ(cfg->time_control.increment, std::chrono::seconds(10));
unsetenv("CHESS_PORT");
unsetenv("CHESS_TIME");
}
} // namespace