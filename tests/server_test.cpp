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

namespace {

class TestClient {
public:
    TestClient(asio::io_context& io, unsigned short port) : socket_(io) {
        socket_.connect(tcp::endpoint(asio::ip::make_address("127.0.0.1"), port));
    }

    void send(std::string_view msg) {
        std::string data(msg);
        data.push_back('\n');
        asio::write(socket_, asio::buffer(data));
    }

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

    std::pair<long long, long long> recv_clock() {
        const std::string line = recv();
        EXPECT_EQ(line.rfind("CLOCK ", 0), std::size_t{0}) << "Ожидалось сообщение CLOCK, получено: " << line;
        std::istringstream iss(line.substr(6));
        long long w_ms = -1;
        long long b_ms = -1;
        iss >> w_ms >> b_ms;
        return {w_ms, b_ms};
    }

    void close() {
        asio::error_code ec;
        [[maybe_unused]] const auto s_ec = socket_.shutdown(tcp::socket::shutdown_both, ec);
        [[maybe_unused]] const auto c_ec = socket_.close(ec);
    }

private:
    tcp::socket socket_;
    asio::streambuf buf_;
};

class ServerTest : public ::testing::Test {
protected:
    void SetUp() override {
        server_ = std::make_unique<checkmate::net::ChessServer>(server_io_, 0);
        port_ = server_->port();
        server_thread_ = std::thread([this]() { server_io_.run(); });
    }

    void TearDown() override {
        server_->stop();
        server_io_.stop();
        if (server_thread_.joinable()) {
            server_thread_.join();
        }
    }

    asio::io_context server_io_;
    std::unique_ptr<checkmate::net::ChessServer> server_;
    unsigned short port_ = 0;
    std::thread server_thread_;
};

TEST_F(ServerTest, LobbyPingAndDisconnectBeforeMatch) {
    asio::io_context client_io;

    TestClient first(client_io, port_);
    EXPECT_EQ(first.recv(), "WAITING_OPPONENT");

    first.send("PING");
    EXPECT_EQ(first.recv(), "PONG");

    // Первый игрок отключается до прихода второго
    first.close();

    // Небольшая пауза, чтобы сервер успел обработать разрыв в очереди
    std::this_thread::sleep_for(std::chrono::milliseconds(20));

    // Следующий подключившийся снова должен стать первым (белыми)
    TestClient next_first(client_io, port_);
    EXPECT_EQ(next_first.recv(), "WAITING_OPPONENT");

    TestClient second(client_io, port_);
    EXPECT_EQ(next_first.recv(), "WELCOME white");
    EXPECT_EQ(second.recv(), "WELCOME black");
    EXPECT_EQ(next_first.recv(), "TIME_CONTROL 300000 0");
    EXPECT_EQ(second.recv(), "TIME_CONTROL 300000 0");
    EXPECT_EQ(next_first.recv(), "START");
    EXPECT_EQ(second.recv(), "START");
}

TEST_F(ServerTest, ValidationAndFoolsMate) {
    asio::io_context client_io;
    TestClient white(client_io, port_);
    EXPECT_EQ(white.recv(), "WAITING_OPPONENT");

    TestClient black(client_io, port_);
    EXPECT_EQ(white.recv(), "WELCOME white");
    EXPECT_EQ(black.recv(), "WELCOME black");
    EXPECT_EQ(white.recv(), "TIME_CONTROL 300000 0");
    EXPECT_EQ(black.recv(), "TIME_CONTROL 300000 0");
    EXPECT_EQ(white.recv(), "START");
    EXPECT_EQ(black.recv(), "START");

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

TEST_F(ServerTest, ResignAndMidGameDisconnect) {
    asio::io_context client_io;

    // 1. Проверка сдачи (чёрные сдаются во время хода белых)
    {
        TestClient white(client_io, port_);
        EXPECT_EQ(white.recv(), "WAITING_OPPONENT");
        TestClient black(client_io, port_);
        EXPECT_EQ(white.recv(), "WELCOME white");
        EXPECT_EQ(black.recv(), "WELCOME black");
        EXPECT_EQ(white.recv(), "TIME_CONTROL 300000 0");
        EXPECT_EQ(black.recv(), "TIME_CONTROL 300000 0");
        EXPECT_EQ(white.recv(), "START");
        EXPECT_EQ(black.recv(), "START");

        black.send("RESIGN");
        EXPECT_EQ(white.recv(), "GAME_OVER resign_white");
        EXPECT_EQ(black.recv(), "GAME_OVER resign_white");
    }

    // 2. Проверка разрыва соединения во время партии
    {
        TestClient white(client_io, port_);
        EXPECT_EQ(white.recv(), "WAITING_OPPONENT");
        TestClient black(client_io, port_);
        EXPECT_EQ(white.recv(), "WELCOME white");
        EXPECT_EQ(black.recv(), "WELCOME black");
        EXPECT_EQ(white.recv(), "TIME_CONTROL 300000 0");
        EXPECT_EQ(black.recv(), "TIME_CONTROL 300000 0");
        EXPECT_EQ(white.recv(), "START");
        EXPECT_EQ(black.recv(), "START");

        white.close();
        EXPECT_EQ(black.recv(), "OPPONENT_DISCONNECTED");
    }
}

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
        EXPECT_EQ(white.recv(), "WAITING_OPPONENT");
        TestClient black(client_io, port);

        EXPECT_EQ(white.recv(), "WELCOME white");
        EXPECT_EQ(black.recv(), "WELCOME black");
        EXPECT_EQ(white.recv(), "TIME_CONTROL 120 80");
        EXPECT_EQ(black.recv(), "TIME_CONTROL 120 80");
        EXPECT_EQ(white.recv(), "START");
        EXPECT_EQ(black.recv(), "START");

        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        white.send("MOVE e2e4");

        EXPECT_EQ(white.recv(), "MOVE e2e4");
        EXPECT_EQ(black.recv(), "MOVE e2e4");

        const auto [w_ms, b_ms] = white.recv_clock();
        black.recv_clock();
        // Было 120ms, потратили ~20ms, получили +80ms -> должно стать больше 120ms
        EXPECT_GT(w_ms, 120);
        EXPECT_EQ(b_ms, 120);

        // Чёрные не ходят и ждут падения флага (120ms)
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
        EXPECT_EQ(white.recv(), "WAITING_OPPONENT");
        TestClient black(client_io, port);

        EXPECT_EQ(white.recv(), "WELCOME white");
        EXPECT_EQ(black.recv(), "WELCOME black");
        EXPECT_EQ(white.recv(), "TIME_CONTROL 120 80");
        EXPECT_EQ(black.recv(), "TIME_CONTROL 120 80");
        EXPECT_EQ(white.recv(), "START");
        EXPECT_EQ(black.recv(), "START");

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
