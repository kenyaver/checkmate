#include "server_lib.hpp"

#include <asio.hpp>
#include <gtest/gtest.h>

#include <array>
#include <string>
#include <string_view>
#include <thread>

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
        EXPECT_EQ(white.recv(), "START");
        EXPECT_EQ(black.recv(), "START");

        white.close();
        EXPECT_EQ(black.recv(), "OPPONENT_DISCONNECTED");
    }
}

} // namespace