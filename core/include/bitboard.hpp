#pragma once

#include "types.hpp"

#include <bit>
#include <cstdint>
#include <string>

/* оч много оказалось чтива на тему разработки шахмат..
в выбранной архитектуре предлагается использовать в качестве доски 64-битное целочисленное,
что подразумевает, что ходы и проверки ходов/состояний осуществляются через побитовые операции.
такая архитектура позволяет использовать минимум памяти и является более удобной для проверки
всех правил игры по сравнению с двумерным массивом [8][8]*/

namespace checkmate {

using Bitboard = std::uint64_t;

constexpr Bitboard FileABB = 0x0101010101010101ULL;
constexpr Bitboard FileBBB = FileABB << 1;
constexpr Bitboard FileGBB = FileABB << 6;
constexpr Bitboard FileHBB = FileABB << 7;

constexpr Bitboard Rank1BB = 0x00000000000000FFULL;
constexpr Bitboard Rank2BB = Rank1BB << 8;
constexpr Bitboard Rank7BB = Rank1BB << 48;
constexpr Bitboard Rank8BB = Rank1BB << 56;

constexpr Bitboard square_bb(Square s) {
    return 1ULL << static_cast<std::uint8_t>(s);
}

constexpr void set_bit(Bitboard& bb, Square s) {
    bb |= square_bb(s);
}

constexpr void clear_bit(Bitboard& bb, Square s) {
    bb &= ~square_bb(s);
}

constexpr bool test_bit(Bitboard bb, Square s) {
    return (bb & square_bb(s)) != 0;
}

constexpr int popcount(Bitboard bb) {
    return std::popcount(bb);
}

// lsb и pop_lsb нельзя вызывать без проверки тк на пустой доске вернется 64 (NoSquare)
constexpr Square lsb(Bitboard bb) {
    return static_cast<Square>(std::countr_zero(bb));
}

constexpr Square pop_lsb(Bitboard& bb) {
    const Square s = lsb(bb);
    bb &= bb - 1;
    return s;
}

std::string pretty_bitboard(Bitboard bb);

} // namespace checkmate
