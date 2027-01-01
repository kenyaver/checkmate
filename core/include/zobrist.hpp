#pragma once

#include "types.hpp"

#include <array>
#include <cstdint>

/**
 * @file zobrist.hpp
 * @brief Генерация и хранение Zobrist-ключей для 64-битного хеширования шахматных позиций.
 */

namespace checkmate::zobrist {

namespace detail {

/**
 * @brief Детерминированный генератор 64-битных псевдослучайных чисел (xorshift64) для этапа компиляции.
 * @param seed Ссылка на текущее состояние (зерно) генератора, которое обновляется в ходе вызова.
 * @return Следующее 64-битное псевдослучайное число последовательности.
 */
constexpr std::uint64_t next_rand(std::uint64_t& seed) {
    seed ^= seed << 13;
    seed ^= seed >> 7;
    seed ^= seed << 17;
    return seed;
}

/**
 * @brief Набор Zobrist-таблиц для всех компонентов шахматной позиции.
 */
struct ZobristTables {
    std::array<std::array<std::array<std::uint64_t, 64>, 6>, 2> pieces{}; ///< Ключи фигур в разрезе [Color][PieceType][Square].
    std::uint64_t side_to_move = 0;                                       ///< Ключ смены очереди хода (XOR при ходе чёрных)
    std::array<std::uint64_t, 16> castling{};                             ///< Ключи для всех 16 комбинаций прав на рокировку
    std::array<std::uint64_t, 8> ep_file{};                               ///< Ключи для вертикалей (0..7) взятия на проходе
};

/**
 * @brief Инициализирует все Zobrist-таблицы псевдослучайными ключами на этапе компиляции.
 * @return Заполненная структура ZobristTables.
 */
constexpr ZobristTables init_tables() {
    ZobristTables t{};
    std::uint64_t seed = 0x98F107ULL; // Фиксированное начальное зерно для воспроизводимости

    for (int c = 0; c < 2; ++c) {
        for (int pt = 0; pt < 6; ++pt) {
            for (int sq = 0; sq < 64; ++sq) {
                t.pieces[c][pt][sq] = next_rand(seed);
            }
        }
    }

    t.side_to_move = next_rand(seed);

    for (int i = 0; i < 16; ++i) {
        t.castling[i] = next_rand(seed);
    }

    for (int f = 0; f < 8; ++f) {
        t.ep_file[f] = next_rand(seed);
    }

    return t;
}

/// @brief Глобальные предвычисленные Zobrist-таблицы с фиксированным зерном для воспроизводимости хешей.
inline constexpr ZobristTables Tables = init_tables();

} // namespace detail

/// @brief Возвращает случайный ключ для фигуры цвета @p c и типа @p pt на клетке @p sq.
constexpr std::uint64_t piece_key(Color c, PieceType pt, Square sq) {
    return detail::Tables.pieces[static_cast<int>(c)][static_cast<int>(pt)][static_cast<int>(sq)];
}

/// @brief Возвращает ключ очереди хода (применяется через XOR, когда ход чёрных).
constexpr std::uint64_t side_key() {
    return detail::Tables.side_to_move;
}

/// @brief Возвращает ключ для битовой маски прав на рокировку (0..15).
constexpr std::uint64_t castling_key(std::uint8_t rights) {
    return detail::Tables.castling[rights & 0x0F];
}

/// @brief Возвращает ключ для вертикали поля взятия на проходе (0..7).
constexpr std::uint64_t ep_key(int file) {
    return detail::Tables.ep_file[file & 0x07];
}

} // namespace checkmate::zobrist
