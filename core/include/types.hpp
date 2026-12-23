#pragma once

#include <cstdint>

namespace checkmate {

/**
 * @brief Цвет фигуры или стороны в шахматной партии.
 */
enum class Color : std::uint8_t {
    White = 0,
    Black = 1,
    None = 2
};

/**
 * @brief Инвертирует цвет стороны (белые <-> чёрные).
 * @param c Исходный цвет.
 * @return Противоположный цвет.
 */
constexpr Color operator~(Color c) {
    return c == Color::White ? Color::Black : Color::White;
}

/**
 * @brief Тип шахматной фигуры.
 */
enum class PieceType : std::uint8_t {
    Pawn = 0,
    Knight = 1,
    Bishop = 2,
    Rook = 3,
    Queen = 4,
    King = 5,
    None = 6
};

/**
 * @brief Индексы клеток шахматной доски (порядок LERF: A1 = 0, H8 = 63).
 */
enum Square : std::uint8_t {
    A1, B1, C1, D1, E1, F1, G1, H1,
    A2, B2, C2, D2, E2, F2, G2, H2,
    A3, B3, C3, D3, E3, F3, G3, H3,
    A4, B4, C4, D4, E4, F4, G4, H4,
    A5, B5, C5, D5, E5, F5, G5, H5,
    A6, B6, C6, D6, E6, F6, G6, H6,
    A7, B7, C7, D7, E7, F7, G7, H7,
    A8, B8, C8, D8, E8, F8, G8, H8,
    NoSquare = 64
};

/**
 * @brief Представление шахматного хода.
 */
struct Move {
    Square from = NoSquare;
    Square to = NoSquare;
    PieceType promotion = PieceType::None;   ///< Тип фигуры при превращении пешки (PieceType::None, если без превращения).
    bool is_en_passant = false;              ///< Флаг взятия на проходе.
    bool is_castling = false;                ///< Флаг рокировки.

    bool operator==(const Move&) const = default;
};

} // namespace checkmate