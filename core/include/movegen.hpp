#pragma once

#include "position.hpp"
#include "types.hpp"

#include <vector>

namespace checkmate {

    namespace detail {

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
        
        inline constexpr auto KnightAttacksTable = init_knight_attacks();
        inline constexpr auto KingAttacksTable   = init_king_attacks();
        
    } // namespace detail
        
constexpr Bitboard knight_attacks(Square sq) {
    return detail::KnightAttacksTable[static_cast<int>(sq)];
}

constexpr Bitboard king_attacks(Square sq) {
    return detail::KingAttacksTable[static_cast<int>(sq)];
}

Bitboard rook_attacks(Square sq, Bitboard occupied);
Bitboard bishop_attacks(Square sq, Bitboard occupied);
Bitboard queen_attacks(Square sq, Bitboard occupied);
constexpr Bitboard pawn_attacks(Color c, Square sq) {
    const Bitboard bb = square_bb(sq);
    if (c == Color::White) {
        return ((bb & ~FileHBB) << 9) | ((bb & ~FileABB) << 7);
    } else {
        return ((bb & ~FileABB) >> 9) | ((bb & ~FileHBB) >> 7);
    }
}

bool is_square_attacked(const Position& pos, Square sq, Color attacker);
bool is_king_in_check(const Position& pos, Color side);


std::vector<Move> generate_pseudo_legal_moves(const Position& pos);
std::vector<Move> generate_legal_moves(const Position& pos);


enum class GameStatus {
    InProgress,
    Checkmate,
    Stalemate,
    Draw50Moves // Ничья по правилу 50 ходов
};

GameStatus get_game_status(const Position& pos);

} // namespace checkmate
