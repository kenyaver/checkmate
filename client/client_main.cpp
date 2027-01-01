/**
 * @file client_main.cpp
 * @brief Точка входа графического клиента Checkmate (raylib): подключение к серверу, отрисовка доски, часов и статуса партии.
 */

#include "NetClient.hpp"
#include "movegen.hpp"
#include "position.hpp"

#include <raylib.h>
#include <iostream>
#include <optional>
#include <sstream>
#include <string>

namespace {

constexpr int kBoardSize = 640;                      ///< Размер стороны графической шахматной доски в пикселях.
constexpr int kSquareSize = kBoardSize / 8;          ///< Размер стороны одной клетки доски в пикселях.
constexpr int kPanelWidth = 280;                     ///< Ширина боковой информационной панели в пикселях.
constexpr int kScreenWidth = kBoardSize + kPanelWidth; ///< Полная ширина окна приложения в пикселях.
constexpr int kScreenHeight = kBoardSize;            ///< Высота окна приложения в пикселях (равна высоте доски).

/**
 * @brief Возвращает английскую букву обозначения фигуры для отрисовки на клетке.
 * @param pt Тип шахматной фигуры.
 * @return Символ 'P', 'N', 'B', 'R', 'Q' или 'K'; пробел (' ') для PieceType::None и прочих значений.
 */
char piece_to_char(checkmate::PieceType pt) {
    switch (pt) {
        case checkmate::PieceType::Pawn:   return 'P';
        case checkmate::PieceType::Knight: return 'N';
        case checkmate::PieceType::Bishop: return 'B';
        case checkmate::PieceType::Rook:   return 'R';
        case checkmate::PieceType::Queen:  return 'Q';
        case checkmate::PieceType::King:   return 'K';
        default:                           return ' ';
    }
}

/**
 * @brief Форматирует остаток времени на часах в строку вида "MM:SS".
 * @param ms Время в миллисекундах (отрицательные значения приводятся к 0, отображаются целые минуты и секунды).
 * @return Строка времени с ведущими нулями, например "05:00" или "00:09".
 */
std::string format_time(long long ms) {
    if (ms < 0) ms = 0;
    long long total_sec = ms / 1000;
    long long mins = total_sec / 60;
    long long secs = total_sec % 60;
    char buf[32];
    snprintf(buf, sizeof(buf), "%02lld:%02lld", mins, secs);
    return buf;
}

} // namespace

/**
 * @brief Точка входа GUI-клиента.
 * @param argc Количество аргументов командной строки (включая имя исполняемого файла).
 * @param argv Аргументы командной строки: argv[1] — адрес сервера (по умолчанию "127.0.0.1"), argv[2] — порт (по умолчанию "5555").
 * @details Подключается к серверу через NetClient, открывает окно raylib и в цикле (60 FPS) разбирает серверные сообщения
 * (WELCOME, POSITION, START, MOVE, CLOCK, GAME_OVER, OPPONENT_DISCONNECTED, DISCONNECTED), обновляет позицию и часы
 * и отрисовывает доску (с учётом цвета игрока) и боковую панель.
 * @return 0 при закрытии окна пользователем; 1, если не удалось подключиться к серверу.
 */
int main(int argc, char* argv[]) {
    std::string host = (argc > 1) ? argv[1] : "127.0.0.1";
    std::string port = (argc > 2) ? argv[2] : "5555";

    checkmate::client::NetClient net;
    try {
        net.connect(host, port);
    } catch (const std::exception& e) {
        std::cerr << "Не удалось подключиться к серверу: " << e.what() << "\n";
        return 1;
    }

    checkmate::Position pos;
    checkmate::Color my_color = checkmate::Color::White;
    bool flipped = false;
    bool game_started = false;
    std::string status_text = "Waiting for opponent...";
    long long white_time_ms = 300000;
    long long black_time_ms = 300000;

    InitWindow(kScreenWidth, kScreenHeight, "Checkmate");
    SetTargetFPS(60);

    while (!WindowShouldClose()) {
        while (auto msg_opt = net.poll_message()) {
            const std::string& msg = *msg_opt;
            if (msg == "WELCOME white") {
                my_color = checkmate::Color::White;
                flipped = false;
            } else if (msg == "WELCOME black") {
                my_color = checkmate::Color::Black;
                flipped = true;
            } else if (msg.rfind("POSITION ", 0) == 0) {
                pos.set_from_fen(msg.substr(9));
            } else if (msg == "START") {
                game_started = true;
                status_text = (pos.side_to_move() == my_color) ? "Your turn" : "Opponent's turn";
            } else if (msg.rfind("MOVE ", 0) == 0) {
                auto mv = checkmate::uci_to_move(pos, msg.substr(5));
                if (mv.has_value()) {
                    pos.make_move(*mv);
                    status_text = (pos.side_to_move() == my_color) ? "Your turn" : "Opponent's turn";
                }
            } else if (msg.rfind("CLOCK ", 0) == 0) {
                std::istringstream iss(msg.substr(6));
                iss >> white_time_ms >> black_time_ms;
            } else if (msg.rfind("GAME_OVER ", 0) == 0) {
                game_started = false;
                status_text = "Game over: " + msg.substr(10);
            } else if (msg == "OPPONENT_DISCONNECTED" || msg == "DISCONNECTED") {
                game_started = false;
                status_text = msg;
            }
        }

        BeginDrawing();
        ClearBackground(Color{32, 34, 37, 255});

        for (int rank = 0; rank < 8; ++rank) {
            for (int file = 0; file < 8; ++file) {
                int draw_col = flipped ? (7 - file) : file;
                int draw_row = flipped ? rank : (7 - rank);

                int x = draw_col * kSquareSize;
                int y = draw_row * kSquareSize;

                bool is_light = ((rank + file) % 2) != 0;
                Color sq_color = is_light ? Color{238, 238, 210, 255} : Color{118, 150, 86, 255};
                DrawRectangle(x, y, kSquareSize, kSquareSize, sq_color);

                auto sq = static_cast<checkmate::Square>(rank * 8 + file);
                auto pt = pos.piece_on(sq);
                auto col = pos.color_on(sq);

                if (pt != checkmate::PieceType::None) {
                    int cx = x + kSquareSize / 2;
                    int cy = y + kSquareSize / 2;
                    float radius = kSquareSize * 0.38f;

                    Color fill = (col == checkmate::Color::White) ? Color{248, 248, 248, 255} : Color{35, 35, 40, 255};
                    Color border = (col == checkmate::Color::White) ? Color{40, 40, 40, 255} : Color{220, 220, 220, 255};
                    Color text_col = (col == checkmate::Color::White) ? Color{20, 20, 20, 255} : Color{245, 245, 245, 255};

                    DrawCircle(cx, cy, radius, fill);
                    DrawCircleLines(cx, cy, radius, border);

                    char letter[2] = {piece_to_char(pt), '\0'};
                    int font_size = 28;
                    int text_w = MeasureText(letter, font_size);
                    DrawText(letter, cx - text_w / 2, cy - font_size / 2, font_size, text_col);
                }
            }
        }

        int px = kBoardSize + 20;
        DrawText("CHECKMATE", px, 24, 26, RAYWHITE);
        DrawText(flipped ? "You play: BLACK" : "You play: WHITE", px, 70, 18, LIGHTGRAY);

        DrawText(("Black: " + format_time(black_time_ms)).c_str(), px, 130, 22, RAYWHITE);
        DrawText(("White: " + format_time(white_time_ms)).c_str(), px, 170, 22, RAYWHITE);

        DrawText("Status:", px, 230, 18, GRAY);
        DrawText(status_text.c_str(), px, 255, 18, YELLOW);

        EndDrawing();
    }

    CloseWindow();
    net.disconnect();
    return 0;
}
