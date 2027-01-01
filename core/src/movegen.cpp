/**
 * @file movegen.cpp
 * @brief Реализация генерации атак и ходов, проверки шаха, определения статуса партии и UCI-преобразований.
 * @details Doxygen-документация публичных функций находится в movegen.hpp; здесь документируются вспомогательные функции внутренней линковки.
 */

#include "movegen.hpp"

namespace checkmate {

namespace {

/**
 * @brief Вспомогательная функция для пускания лучей скользящей фигуры по четырём направлениям.
 * @param sq Исходная клетка скользящей фигуры.
 * @param occupied Битборд всех занятых клеток на доске (блокирует дальнейший ход луча, но клетка с фигурой включается в атаку).
 * @param dr Массив из 4 смещений по горизонтали (номеру ряда) для каждого направления.
 * @param df Массив из 4 смещений по вертикали (номеру файла) для каждого направления.
 * @return Битборд всех атакуемых клеток с учётом блокирующих фигур и границ доски.
 */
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

/// @brief Маска светлых (белых) полей доски (используется для проверки однопольных слонов).
constexpr Bitboard LightSquaresBB = 0x55AA55AA55AA55AAULL;
/// @brief Маска тёмных (чёрных) полей доски (дополнение LightSquaresBB).
constexpr Bitboard DarkSquaresBB  = ~LightSquaresBB;

/**
 * @brief Проверяет, достаточно ли материала на доске хотя бы у одной из сторон для возможного мата.
 * @details Ничья по недостатку материала фиксируется для случаев: K vs K, K+N vs K, K+B vs K,
 * а также K+B vs K+B при слонах, стоящих на полях одного цвета.
 * @note Наличие на доске хотя бы одной пешки, ладьи или ферзя сразу означает достаточный материал.
 * @param pos Текущая игровая позиция.
 * @return true, если на доске недостаточно материала для мата, иначе false.
 */
bool is_insufficient_material(const Position& pos) {
    // Если есть хотя бы одна пешка, ладья или ферзь — мат возможен
    if (pos.pieces(Color::White, PieceType::Pawn)   | pos.pieces(Color::Black, PieceType::Pawn) |
        pos.pieces(Color::White, PieceType::Rook)   | pos.pieces(Color::Black, PieceType::Rook) |
        pos.pieces(Color::White, PieceType::Queen)  | pos.pieces(Color::Black, PieceType::Queen)) {
        return false;
    }

    const Bitboard white_knights = pos.pieces(Color::White, PieceType::Knight);
    const Bitboard black_knights = pos.pieces(Color::Black, PieceType::Knight);
    const Bitboard white_bishops = pos.pieces(Color::White, PieceType::Bishop);
    const Bitboard black_bishops = pos.pieces(Color::Black, PieceType::Bishop);

    const int wn = popcount(white_knights);
    const int bn = popcount(black_knights);
    const int wb = popcount(white_bishops);
    const int bb = popcount(black_bishops);

    const int total_minors = wn + bn + wb + bb;

    // 1. Король против короля (K vs K)
    if (total_minors == 0) {
        return true;
    }

    // 2. Король и одна лёгкая фигура против голого короля (K+N vs K или K+B vs K)
    if (total_minors == 1) {
        return true;
    }

    // 3. Король и слон против короля и слона ОДНОГО цвета полей (K+B vs K+B)
    if (total_minors == 2 && wb == 1 && bb == 1) {
        const bool white_on_light = (white_bishops & LightSquaresBB) != 0;
        const bool black_on_light = (black_bishops & LightSquaresBB) != 0;
        if (white_on_light == black_on_light) {
            return true;
        }
    }

    return false;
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

    /**
     * @brief Добавляет все четыре варианта превращения пешки (ферзь, ладья, слон, конь) для хода from -> to.
     * @param moves Вектор, в который дописываются сгенерированные ходы.
     * @param from Исходная клетка пешки.
     * @param to Крайняя горизонталь, на которую превращается пешка.
     */
    void add_promotions(std::vector<Move>& moves, Square from, Square to) {
        moves.push_back(Move{from, to, PieceType::Queen,  false, false});
        moves.push_back(Move{from, to, PieceType::Rook,   false, false});
        moves.push_back(Move{from, to, PieceType::Bishop, false, false});
        moves.push_back(Move{from, to, PieceType::Knight, false, false});
    }

    /**
     * @brief Генерирует псевдолегальные ходы всех пешек активной стороны.
     * @details Учитываются ход на одну и две клетки вперёд, взятия по диагонали, превращения и взятие на проходе.
     * @param pos Текущая игровая позиция.
     * @param moves Вектор, в который дописываются ходы пешек.
     */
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

            // Взятие на проходе
            Square ep = pos.ep_square();
            if (ep != NoSquare && test_bit(attacks, ep)) {
                moves.push_back(Move{from, ep, PieceType::None, true, false});
            }
        }
    }

    /**
     * @brief Генерация псевдолегальных ходов (не пешек и не рокировки) для всех фигур заданного типа активной стороны.
     * @param pos Текущая игровая позиция.
     * @param pt Тип фигуры (конь, слон, ладья, ферзь или король).
     * @param moves Вектор, в который дописываются сгенерированные ходы.
     */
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

            attacks &= ~our_pieces;
    
            while (attacks) {
                Square to = pop_lsb(attacks);
                moves.push_back(Move{from, to});
            }
        }
    }


    /**
     * @brief Генерирует псевдолегальные рокировки (короткую и длинную) для активной стороны.
     * @details Проверяет права на рокировку, отсутствие фигур на проходимых клетках и то, что король
     * не находится под шахом и не проходит через битые поля.
     * @param pos Текущая игровая позиция.
     * @param moves Вектор, в который дописываются ходы рокировки (с флагом is_castling = true).
     */
    void generate_castling_moves(const Position& pos, std::vector<Move>& moves) {
        const Color us = pos.side_to_move();
        const Color them = ~us;
        const Bitboard occ = pos.occupied();
        const std::uint8_t rights = pos.castling_rights();

        if (is_king_in_check(pos, us)) {
            return;
        }

        if (us == Color::White) {
            // Короткая рокировка белых (O-O): e1 -> g1
            if ((rights & WhiteOO) && !test_bit(occ, F1) && !test_bit(occ, G1)) {
                if (!is_square_attacked(pos, F1, them) && !is_square_attacked(pos, G1, them)) {
                    moves.push_back(Move{E1, G1, PieceType::None, false, true});
                }
            }
            // Длинная рокировка белых (O-O-O): e1 -> c1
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
    moves.reserve(64);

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
        Position next_pos = pos;
        next_pos.make_move(m);
        if (!is_king_in_check(next_pos, us)) {
            legal_moves.push_back(m);
        }
    }

    return legal_moves;
}

GameStatus get_game_status(const Position& pos) {
    const std::vector<Move> legal_moves = generate_legal_moves(pos);

    if (legal_moves.empty()) {
        if (is_king_in_check(pos, pos.side_to_move())) {
            return GameStatus::Checkmate;
        }
        return GameStatus::Stalemate;
    }

    if (is_insufficient_material(pos)) {
        return GameStatus::DrawInsufficientMaterial;
    }

    if (pos.is_threefold_repetition()) {
        return GameStatus::DrawThreefoldRepetition;
    }

    if(pos.get_halfmove_clock() >= 100) {
        return GameStatus::Draw50Moves;
    }

    return GameStatus::InProgress;
}

std::string move_to_uci(Move m) {
    if (m.from == NoSquare || m.to == NoSquare) {
        return "0000";
    }
    std::string res;
    res.reserve(5);
    res.push_back(static_cast<char>('a' + (m.from % 8)));
    res.push_back(static_cast<char>('1' + (m.from / 8)));
    res.push_back(static_cast<char>('a' + (m.to % 8)));
    res.push_back(static_cast<char>('1' + (m.to / 8)));

    switch (m.promotion) {
        case PieceType::Queen:  res.push_back('q'); break;
        case PieceType::Rook:   res.push_back('r'); break;
        case PieceType::Bishop: res.push_back('b'); break;
        case PieceType::Knight: res.push_back('n'); break;
        default: break;
    }
    return res;
}

std::optional<Move> uci_to_move(const Position& pos, std::string_view uci_str) {
    if (uci_str.size() < 4) {
        return std::nullopt;
    }

    const int from_file = uci_str[0] - 'a';
    const int from_rank = uci_str[1] - '1';
    const int to_file   = uci_str[2] - 'a';
    const int to_rank   = uci_str[3] - '1';

    if (from_file < 0 || from_file > 7 || from_rank < 0 || from_rank > 7 ||
        to_file < 0   || to_file > 7   || to_rank < 0   || to_rank > 7) {
        return std::nullopt;
    }

    const Square from = static_cast<Square>(from_rank * 8 + from_file);
    const Square to   = static_cast<Square>(to_rank * 8 + to_file);

    PieceType promo = PieceType::None;
    if (uci_str.size() >= 5) {
        switch (uci_str[4]) {
            case 'q': promo = PieceType::Queen;  break;
            case 'r': promo = PieceType::Rook;   break;
            case 'b': promo = PieceType::Bishop; break;
            case 'n': promo = PieceType::Knight; break;
            default:  return std::nullopt;
        }
    }

    for (const Move& legal : generate_legal_moves(pos)) {
        if (legal.from == from && legal.to == to && legal.promotion == promo) {
            return legal;
        }
    }

    return std::nullopt;
}

} // namespace checkmate
