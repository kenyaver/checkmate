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

namespace {

    // добавление 4 вариантов превращения пешки
    void add_promotions(std::vector<Move>& moves, Square from, Square to) {
        moves.push_back(Move{from, to, PieceType::Queen,  false, false});
        moves.push_back(Move{from, to, PieceType::Rook,   false, false});
        moves.push_back(Move{from, to, PieceType::Bishop, false, false});
        moves.push_back(Move{from, to, PieceType::Knight, false, false});
    }
    
    // Генерация ходов пешек
    void generate_pawn_moves(const Position& pos, std::vector<Move>& moves) {
        const Color us = pos.side_to_move();
        const Color them = ~us;
        const Bitboard pawns = pos.pieces(us, PieceType::Pawn);
        const Bitboard empty = ~pos.occupied();
        const Bitboard enemies = pos.pieces(them);
    
        const Bitboard promo_rank = (us == Color::White) ? Rank8BB : Rank1BB;
        const Bitboard start_rank = (us == Color::White) ? Rank2BB : Rank7BB;
    
        Bitboard temp_pawns = pawns;
        while (temp_pawns) {
            Square from = pop_lsb(temp_pawns);
            Square to = static_cast<Square>(us == Color::White ? from + 8 : from - 8);
    
            if (test_bit(empty, to)) {
                if (test_bit(promo_rank, to)) {
                    add_promotions(moves, from, to);
                } else {
                    moves.push_back(Move{from, to});
    
                    // Двойной ход с начальной позиции
                    if (test_bit(start_rank, from)) {
                        Square to2 = static_cast<Square>(us == Color::White ? from + 16 : from - 16);
                        if (test_bit(empty, to2)) {
                            moves.push_back(Move{from, to2});
                        }
                    }
                }
            }
        }

        temp_pawns = pawns;
        while (temp_pawns) {
            Square from = pop_lsb(temp_pawns);
            Bitboard attacks = pawn_attacks(us, from);
    
            // Обычные взятия фигур противника
            Bitboard captures = attacks & enemies;
            while (captures) {
                Square to = pop_lsb(captures);
                if (test_bit(promo_rank, to)) {
                    add_promotions(moves, from, to);
                } else {
                    moves.push_back(Move{from, to});
                }
            }
    
            // Взятие на проходе (En Passant)
            Square ep = pos.ep_square();
            if (ep != NoSquare && test_bit(attacks, ep)) {
                moves.push_back(Move{from, ep, PieceType::None, true, false});
            }
        }
    }
    
    // Генерация ходов для остальных фигур (конь, слон, ладья, ферзь, король)
    void generate_piece_moves(const Position& pos, PieceType pt, std::vector<Move>& moves) {
        const Color us = pos.side_to_move();
        const Bitboard our_pieces = pos.pieces(us);
        const Bitboard occ = pos.occupied();
    
        Bitboard pieces = pos.pieces(us, pt);
        while (pieces) {
            Square from = pop_lsb(pieces);
            Bitboard attacks = 0;
    
            switch (pt) {
                case PieceType::Knight: attacks = knight_attacks(from); break;
                case PieceType::Bishop: attacks = bishop_attacks(from, occ); break;
                case PieceType::Rook:   attacks = rook_attacks(from, occ); break;
                case PieceType::Queen:  attacks = queen_attacks(from, occ); break;
                case PieceType::King:   attacks = king_attacks(from); break;
                default: break;
            }
    
            // Исключаем клетки, занятые своими фигурами
            attacks &= ~our_pieces;
    
            while (attacks) {
                Square to = pop_lsb(attacks);
                moves.push_back(Move{from, to});
            }
        }
    }
    
    // Генерация рокировок
    void generate_castling_moves(const Position& pos, std::vector<Move>& moves) {
        const Color us = pos.side_to_move();
        const Color them = ~us;
        const Bitboard occ = pos.occupied();
        const std::uint8_t rights = pos.castling_rights();
    
        // Рокировка невозможна, если король под шахом
        if (is_king_in_check(pos, us)) {
            return;
        }
    
        if (us == Color::White) {
            // Короткая рокировка белых (O-O): e1 -> g1, клетки f1 и g1 свободны и не под боем
            if ((rights & WhiteOO) && !test_bit(occ, F1) && !test_bit(occ, G1)) {
                if (!is_square_attacked(pos, F1, them) && !is_square_attacked(pos, G1, them)) {
                    moves.push_back(Move{E1, G1, PieceType::None, false, true});
                }
            }
            // Длинная рокировка белых (O-O-O): e1 -> c1, клетки d1, c1, b1 свободны; d1 и c1 не под боем
            if ((rights & WhiteOOO) && !test_bit(occ, D1) && !test_bit(occ, C1) && !test_bit(occ, B1)) {
                if (!is_square_attacked(pos, D1, them) && !is_square_attacked(pos, C1, them)) {
                    moves.push_back(Move{E1, C1, PieceType::None, false, true});
                }
            }
        } else {
            // Короткая рокировка чёрных (o-o): e8 -> g8
            if ((rights & BlackOO) && !test_bit(occ, F8) && !test_bit(occ, G8)) {
                if (!is_square_attacked(pos, F8, them) && !is_square_attacked(pos, G8, them)) {
                    moves.push_back(Move{E8, G8, PieceType::None, false, true});
                }
            }
            // Длинная рокировка чёрных (o-o-o): e8 -> c8
            if ((rights & BlackOOO) && !test_bit(occ, D8) && !test_bit(occ, C8) && !test_bit(occ, B8)) {
                if (!is_square_attacked(pos, D8, them) && !is_square_attacked(pos, C8, them)) {
                    moves.push_back(Move{E8, C8, PieceType::None, false, true});
                }
            }
        }
    }
    
} // namespace
    
    std::vector<Move> generate_pseudo_legal_moves(const Position& pos) {
        std::vector<Move> moves;
        moves.reserve(64); // Оптимизация: избегаем лишних реаллокаций (в среднем ~35 ходов в позиции)
    
        generate_pawn_moves(pos, moves);
        generate_piece_moves(pos, PieceType::Knight, moves);
        generate_piece_moves(pos, PieceType::Bishop, moves);
        generate_piece_moves(pos, PieceType::Rook, moves);
        generate_piece_moves(pos, PieceType::Queen, moves);
        generate_piece_moves(pos, PieceType::King, moves);
        generate_castling_moves(pos, moves);
    
        return moves;
    }
    
    std::vector<Move> generate_legal_moves(const Position& pos) {
        std::vector<Move> pseudo_moves = generate_pseudo_legal_moves(pos);
        std::vector<Move> legal_moves;
        legal_moves.reserve(pseudo_moves.size());
    
        const Color us = pos.side_to_move();
    
        for (const Move& m : pseudo_moves) {
            Position next_pos = pos; // Копируем текущую позицию
            next_pos.make_move(m);
            // Проверяем, не остался ли наш король под шахом после совершения хода
            if (!is_king_in_check(next_pos, us)) {
                legal_moves.push_back(m);
            }
        }
    
        return legal_moves;
    }
    
    GameStatus get_game_status(const Position& pos) {
        // Примечание: в Position пока нет публичного геттера для halfmove_clock_,
        // поэтому проверку Draw50Moves можно активировать сразу после его добавления.
        // if (pos.halfmove_clock() >= 100) return GameStatus::Draw50Moves;
    
        const std::vector<Move> legal_moves = generate_legal_moves(pos);
    
        if (legal_moves.empty()) {
            if (is_king_in_check(pos, pos.side_to_move())) {
                return GameStatus::Checkmate;
            }
            return GameStatus::Stalemate;
        }
    
        return GameStatus::InProgress;
    }

} // namespace checkmate
