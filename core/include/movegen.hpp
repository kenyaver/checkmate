#pragma once

#include "position.hpp"
#include "types.hpp"

#include <vector>
#include <optional>

/**
 * @file movegen.hpp
 * @brief Генерация атак и шахматных ходов (псевдолегальных и легальных), проверка шаха, статус партии и UCI-нотация.
 */

namespace checkmate {

    /**
     * @namespace checkmate::detail
     * @brief Внутренние предвычисленные таблицы атак, вычисляемые на этапе компиляции.
     */
    namespace detail {

        /**
         * @brief Вычисляет на этапе компиляции таблицу атак коня для всех 64 клеток доски.
         * @return Массив битбордов, где каждый элемент содержит маску атакуемых конём полей.
         */
        constexpr std::array<Bitboard, 64> init_knight_attacks() {
            std::array<Bitboard, 64> table{};
            for (int sq = 0; sq < 64; ++sq) {
                Bitboard b = square_bb(static_cast<Square>(sq));
                Bitboard attacks = 0;
                attacks |= (b & ~FileHBB) << 17;
                attacks |= (b & ~FileABB) << 15;
                attacks |= (b & ~(FileGBB | FileHBB)) << 10;
                attacks |= (b & ~(FileABB | FileBBB)) << 6;
                attacks |= (b & ~FileABB) >> 17;
                attacks |= (b & ~FileHBB) >> 15;
                attacks |= (b & ~(FileABB | FileBBB)) >> 10;
                attacks |= (b & ~(FileGBB | FileHBB)) >> 6;
                table[sq] = attacks;
            }
            return table;
        }
        
        /**
         * @brief Вычисляет на этапе компиляции таблицу атак короля для всех 64 клеток доски.
         * @return Массив битбордов, где каждый элемент содержит маску соседних клеток для короля.
         */
        constexpr std::array<Bitboard, 64> init_king_attacks() {
            std::array<Bitboard, 64> table{};
            for (int sq = 0; sq < 64; ++sq) {
                Bitboard b = square_bb(static_cast<Square>(sq));
                Bitboard attacks = 0;
                attacks |= (b << 8) | (b >> 8);
                attacks |= (b & ~FileHBB) << 1;
                attacks |= (b & ~FileABB) >> 1;
                attacks |= ((b & ~FileHBB) << 9) | ((b & ~FileHBB) >> 7);
                attacks |= ((b & ~FileABB) << 7) | ((b & ~FileABB) >> 9);
                table[sq] = attacks;
            }
            return table;
        }
        
        /// @brief Предвычисленная таблица атак коня.
        inline constexpr auto KnightAttacksTable = init_knight_attacks();
        /// @brief Предвычисленная таблица атак короля.
        inline constexpr auto KingAttacksTable   = init_king_attacks();
        
    } // namespace detail
        
/**
 * @brief Возвращает битборд полей, атакуемых конём с указанной клетки.
 * @param sq Клетка расположения коня.
 * @return Битовая маска атакуемых клеток.
 */
constexpr Bitboard knight_attacks(Square sq) {
    return detail::KnightAttacksTable[static_cast<int>(sq)];
}

/**
 * @brief Возвращает битборд полей, атакуемых королём с указанной клетки.
 * @param sq Клетка расположения короля.
 * @return Битовая маска атакуемых клеток.
 */
constexpr Bitboard king_attacks(Square sq) {
    return detail::KingAttacksTable[static_cast<int>(sq)];
}

/**
 * @brief Вычисляет битборд атак ладьи с учётом занятых клеток на доске.
 * @param sq Клетка расположения ладьи.
 * @param occupied Битовая маска всех занятых клеток на доске.
 * @return Битовая маска полей, находящихся под боем ладьи.
 */
Bitboard rook_attacks(Square sq, Bitboard occupied);

/**
 * @brief Вычисляет битборд атак слона с учётом занятых клеток на доске.
 * @param sq Клетка расположения слона.
 * @param occupied Битовая маска всех занятых клеток на доске.
 * @return Битовая маска полей, находящихся под боем слона.
 */
Bitboard bishop_attacks(Square sq, Bitboard occupied);

/**
 * @brief Вычисляет битборд атак ферзя с учётом занятых клеток на доске.
 * @param sq Клетка расположения ферзя.
 * @param occupied Битовая маска всех занятых клеток на доске.
 * @return Битовая маска полей, находящихся под боем ферзя.
 */
Bitboard queen_attacks(Square sq, Bitboard occupied);

/**
 * @brief Вычисляет битборд полей, атакуемых пешкой указанного цвета с заданной клетки.
 * @param c Цвет пешки (определяет направление атаки).
 * @param sq Клетка расположения пешки.
 * @return Битовая маска диагональных полей, которые бьёт пешка.
 */
constexpr Bitboard pawn_attacks(Color c, Square sq) {
    const Bitboard bb = square_bb(sq);
    if (c == Color::White) {
        return ((bb & ~FileHBB) << 9) | ((bb & ~FileABB) << 7);
    } else {
        return ((bb & ~FileABB) >> 9) | ((bb & ~FileHBB) >> 7);
    }
}

/**
 * @brief Проверяет, находится ли заданная клетка под боем фигур указанного цвета.
 * @param pos Текущая игровая позиция.
 * @param sq Проверяемая клетка.
 * @param attacker Цвет атакующей стороны.
 * @return true, если клетка атакована хотя бы одной фигурой стороны @p attacker, иначе false.
 */
bool is_square_attacked(const Position& pos, Square sq, Color attacker);

/**
 * @brief Проверяет, находится ли король указанной стороны под шахом.
 * @param pos Текущая игровая позиция.
 * @param side Цвет проверяемого короля.
 * @return true, если король стороны @p side под шахом, иначе false.
 */
bool is_king_in_check(const Position& pos, Color side);

/**
 * @brief Генерирует список всех псевдолегальных ходов для текущей активной стороны.
 * @note Псевдолегальные ходы соблюдают правила передвижения фигур, но могут оставлять собственного короля под шахом.
 * @param pos Текущая игровая позиция.
 * @return Вектор псевдолегальных ходов.
 */
std::vector<Move> generate_pseudo_legal_moves(const Position& pos);

/**
 * @brief Генерирует список всех строго легальных ходов для текущей активной стороны.
 * @param pos Текущая игровая позиция.
 * @return Вектор легальных ходов, после которых собственный король не находится под шахом.
 */
std::vector<Move> generate_legal_moves(const Position& pos);

/**
 * @brief Статус завершения или продолжения шахматной партии.
 */
enum class GameStatus {
    InProgress,  ///< Партия продолжается.
    Checkmate,   ///< Мат активной стороне.
    Stalemate,   ///< Пат (ничья из-за отсутствия легальных ходов без шаха).
    Draw50Moves,  ///< Ничья по правилу 50 ходов.
    DrawInsufficientMaterial, ///< Недостаточно фигур для мата.
    DrawThreefoldRepetition ///< Троекратное повторение позиций фигур на доске.
};

/**
 * @brief Определяет текущее состояние партии (продолжается, мат, пат или ничья).
 * @param pos Текущая игровая позиция.
 * @return Значение из перечисления GameStatus.
 */
GameStatus get_game_status(const Position& pos);

/**
 * @brief Преобразует ход в стандартную строковую UCI-нотацию (например, "e2e4", "e7e8q").
 * @param m Ход для преобразования.
 * @return Строка вида «откуда-куда» с суффиксом превращения (q/r/b/n) либо "0000", если клетки хода равны NoSquare.
 */
 std::string move_to_uci(Move m);

 /**
  * @brief Находит легальный ход в текущей позиции по строке UCI-нотации.
  * @param pos Текущая игровая позиция.
  * @param uci_str Строка хода в UCI-формате (например, "e2e4" или "e7e8q"), длиной не менее 4 символов.
  * @return Объект Move, если строка корректна и соответствующий ход легален в позиции @p pos, иначе std::nullopt.
  */
 std::optional<Move> uci_to_move(const Position& pos, std::string_view uci_str);

} // namespace checkmate
