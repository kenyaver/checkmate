#include "movegen.hpp"
#include <array>

namespace checkmate {

namespace {
// Вспомогательная функция для пускания луча скользящей фигуры
Bitboard sliding_attacks(Square sq, Bitboard occupied, const int (&dr)[4], const int (&df)[4]) {
    Bitboard attacks = 0;
    const int start_rank = sq / 8;
    const int start_file = sq % 8;

    for (int dir = 0; dir < 4; ++dir) {
        int r = start_rank + dr[dir];
        int f = start_file + df[dir];
        while (r >= 0 && r < 8 && f >= 0 && f < 8) {
            Square target = static_cast<Square>(r * 8 + f);
            set_bit(attacks, target);
            // Если на клетке стоит любая фигура — включаем её в атаку и останавливаем луч
            if (test_bit(occupied, target)) {
                break;
            }
            r += dr[dir];
            f += df[dir];
        }
    }
    return attacks;
}

} // namespace

Bitboard rook_attacks(Square sq, Bitboard occupied) {
    constexpr int dr[4] = {1, -1, 0, 0};
    constexpr int df[4] = {0, 0, 1, -1};
    return sliding_attacks(sq, occupied, dr, df);
}

Bitboard bishop_attacks(Square sq, Bitboard occupied) {
    constexpr int dr[4] = {1, 1, -1, -1};
    constexpr int df[4] = {1, -1, 1, -1};
    return sliding_attacks(sq, occupied, dr, df);
}

Bitboard queen_attacks(Square sq, Bitboard occupied) {
    return rook_attacks(sq, occupied) | bishop_attacks(sq, occupied);
}

bool is_square_attacked(const Position& pos, Square sq, Color attacker) {
    if (pawn_attacks(~attacker, sq) & pos.pieces(attacker, PieceType::Pawn)) {
        return true;
    }
    if (knight_attacks(sq) & pos.pieces(attacker, PieceType::Knight)) {
        return true;
    }
    if (king_attacks(sq) & pos.pieces(attacker, PieceType::King)) {
        return true;
    }
    
    const Bitboard occ = pos.occupied();
    const Bitboard rooks_queens   = pos.pieces(attacker, PieceType::Rook)   | pos.pieces(attacker, PieceType::Queen);
    const Bitboard bishops_queens = pos.pieces(attacker, PieceType::Bishop) | pos.pieces(attacker, PieceType::Queen);

    if (rook_attacks(sq, occ) & rooks_queens) {
        return true;
    }
    if (bishop_attacks(sq, occ) & bishops_queens) {
        return true;
    }
    return false;
}

bool is_king_in_check(const Position& pos, Color side) {
    const Bitboard king_bb = pos.pieces(side, PieceType::King);
    if (king_bb == 0) {
        return false;
    }
    const Square king_sq = lsb(king_bb);
    return is_square_attacked(pos, king_sq, ~side);
}

} // namespace checkmate
