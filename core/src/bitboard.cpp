/**
 * @file bitboard.cpp
 * @brief Реализация функций визуализации битбордов (объявлены в bitboard.hpp).
 */

#include "bitboard.hpp"

#include <sstream>

namespace checkmate {

    std::string pretty_bitboard(Bitboard bb) {
        std::ostringstream out;
        out << "+---+---+---+---+---+---+---+---+\n";
        for (int rank = 7; rank >= 0; --rank) {
            for (int file = 0; file < 8; ++file) {
                Square sq = static_cast<Square>(rank * 8 + file);
                out << (test_bit(bb, sq) ? "| X " : "|   ");
            }
            out << "| " << (rank + 1) << "\n+---+---+---+---+---+---+---+---+\n";
        }
        out << "  a   b   c   d   e   f   g   h\n";
        return out.str();
    }

} // namespace checkmate
