#pragma once

#include "types.hpp"

#include <bit>
#include <cstdint>
#include <string>

/**
 * @file bitboard.hpp
 * @brief Определение типа Bitboard, констант вертикалей/горизонталей и побитовых операций над доской.
 * @details В основе архитектуры лежит представление шахматной доски в виде 64-битного беззнакового целого,
 * где каждый бит соответствует одной клетке (A1 = бит 0, H8 = бит 63). Это позволяет выполнять проверки
 * правил и генерацию ходов за O(1) с помощью побитовых инструкций процессора.
 */

 namespace checkmate {

    /// @brief 64-битная битовая маска шахматной доски (1 бит = 1 клетка).
    using Bitboard = std::uint64_t;
    
    constexpr Bitboard FileABB = 0x0101010101010101ULL; ///< Маска вертикали A.
    constexpr Bitboard FileBBB = FileABB << 1;          ///< Маска вертикали B.
    constexpr Bitboard FileGBB = FileABB << 6;          ///< Маска вертикали G.
    constexpr Bitboard FileHBB = FileABB << 7;          ///< Маска вертикали H.
    
    constexpr Bitboard Rank1BB = 0x00000000000000FFULL; ///< Маска 1-й горизонтали.
    constexpr Bitboard Rank2BB = Rank1BB << 8;          ///< Маска 2-й горизонтали.
    constexpr Bitboard Rank7BB = Rank1BB << 48;         ///< Маска 7-й горизонтали.
    constexpr Bitboard Rank8BB = Rank1BB << 56;         ///< Маска 8-й горизонтали.
    
    /**
     * @brief Создаёт битборд с единственным установленным битом на указанной клетке.
     * @param s Индекс клетки доски.
     * @return Битовая маска с единицей в позиции @p s.
     */
    constexpr Bitboard square_bb(Square s) {
        return 1ULL << static_cast<std::uint8_t>(s);
    }
    
    /**
     * @brief Устанавливает бит (в 1), соответствующий указанной клетке.
     * @param bb Ссылка на изменяемый битборд.
     * @param s Индекс клетки.
     */
    constexpr void set_bit(Bitboard& bb, Square s) {
        bb |= square_bb(s);
    }
    
    /**
     * @brief Сбрасывает бит (в 0), соответствующий указанной клетке.
     * @param bb Ссылка на изменяемый битборд.
     * @param s Индекс клетки.
     */
    constexpr void clear_bit(Bitboard& bb, Square s) {
        bb &= ~square_bb(s);
    }
    
    /**
     * @brief Проверяет, установлен ли бит на указанной клетке.
     * @param bb Проверяемый битборд.
     * @param s Индекс клетки.
     * @return true, если бит на клетке @p s равен 1, иначе false.
     */
    constexpr bool test_bit(Bitboard bb, Square s) {
        return (bb & square_bb(s)) != 0;
    }
    
    /**
     * @brief Подсчитывает количество установленных битов (фигур/клеток) в битборде.
     * @param bb Исходный битборд.
     * @return Число единичных битов (от 0 до 64).
     */
    constexpr int popcount(Bitboard bb) {
        return std::popcount(bb);
    }
    
    /**
     * @brief Возвращает индекс младшего установленного бита (Least Significant Bit).
     * @warning Нельзя вызывать для пустого битборда (@p bb == 0), так как вернётся Square::NoSquare (64).
     * @param bb Ненулевой битборд.
     * @return Индекс первой занятой клетки от A1 к H8.
     */
    constexpr Square lsb(Bitboard bb) {
        return static_cast<Square>(std::countr_zero(bb));
    }
    
    /**
     * @brief Извлекает индекс младшего установленного бита и сбрасывает его в битборде.
     * @warning Нельзя вызывать для пустого битборда (@p bb == 0), так как вернётся Square::NoSquare (64).
     * @param bb Ссылка на ненулевой битборд, из которого удаляется младший бит.
     * @return Индекс извлечённой клетки.
     */
    constexpr Square pop_lsb(Bitboard& bb) {
        const Square s = lsb(bb);
        bb &= bb - 1;
        return s;
    }
    
    /**
     * @brief Формирует наглядное строковое представление битборда в виде сетки 8x8 ('1' и '.').
     * @param bb Битборд для визуализации.
     * @return Многострочная строка для отладочного вывода в консоль.
     */
    std::string pretty_bitboard(Bitboard bb);
    
} // namespace checkmate
