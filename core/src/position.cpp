/**
 * @file position.cpp
 * @brief Реализация методов класса Position: парсинг FEN, применение ходов, пересчёт Zobrist-хеша и проверка троекратного повторения.
 * @details Doxygen-документация публичных и приватных методов находится в файле position.hpp.
 */

#include "bitboard.hpp"
#include "position.hpp"
#include "types.hpp"
#include "zobrist.hpp"

#include <cctype>
#include <climits>
#include <sstream>
#include <stdexcept>
#include <charconv>
#include <string_view>

namespace checkmate {

Position::Position() { set_from_fen(startFEN); }

void Position::put_piece(Color c, PieceType pt, Square sq) {
    set_bit(by_color_[static_cast<int>(c)], sq);
    set_bit(by_type_[static_cast<int>(pt)], sq);
}

void Position::remove_piece(Color c, PieceType pt, Square sq) {
    clear_bit(by_color_[static_cast<int>(c)], sq);
    clear_bit(by_type_[static_cast<int>(pt)], sq);
}

Color Position::color_on(Square sq) const {
    if(test_bit(by_color_[0], sq)) return Color::White;
    if(test_bit(by_color_[1], sq)) return Color::Black;
    return Color::None;
}

PieceType Position::piece_on(Square sq) const {
    for(int pt = 0; pt < 6; pt++) {
        if(test_bit(by_type_[pt], sq)) return static_cast<PieceType>(pt);
    }
    return PieceType::None;
}

bool Position::try_set_from_fen(const std::string_view fen) {
    const Position backup = *this;

    auto fail = [&]() {
        *this = backup;
        return false;
    };

    by_color_.fill(0);
    by_type_.fill(0);
    side_to_move_ = Color::White;
    castling_ = CastlingRights::NoCastling;
    ep_square_ = NoSquare;
    halfmove_clock_ = 0;
    fullmove_number_ = 1;

    std::istringstream ss{std::string(fen)};
    std::string board_part, turn_part, castling_part, ep_part;
    if (!(ss >> board_part >> turn_part >> castling_part >> ep_part)) {
        return fail();
    }

    std::string halfmove_str, fullmove_str;
    if (ss >> halfmove_str) {
        if (!(ss >> fullmove_str)) {
            return fail(); // передано 5 полей вместо 4 или 6
        }
        auto [p1, ec1] = std::from_chars(halfmove_str.data(), halfmove_str.data() + halfmove_str.size(), halfmove_clock_);
        auto [p2, ec2] = std::from_chars(fullmove_str.data(), fullmove_str.data() + fullmove_str.size(), fullmove_number_);
        if (ec1 != std::errc{} || p1 != halfmove_str.data() + halfmove_str.size() ||
            ec2 != std::errc{} || p2 != fullmove_str.data() + fullmove_str.size() ||
            halfmove_clock_ < 0 || fullmove_number_ < 1) {
            return fail();
        }
    }

    ss >> std::ws;
    if (!ss.eof()) {
        return fail();
    }

    int rank = 7;
    int file = 0;
    for (char ch : board_part) {
        if (ch == '/') {
            if (file != 8 || rank == 0) {
                return fail();
            }
            rank--;
            file = 0;
        } else if (std::isdigit(static_cast<unsigned char>(ch))) {
            const int step = ch - '0';
            if (step < 1 || step > 8 || file + step > 8) {
                return fail();
            }
            file += step;
        } else {
            if (file >= 8) {
                return fail();
            }
            const Color c = std::isupper(static_cast<unsigned char>(ch)) ? Color::White : Color::Black;
            PieceType pt = PieceType::None;

            switch (std::tolower(static_cast<unsigned char>(ch))) {
                case 'p':
                    if (rank == 0 || rank == 7) return fail();
                    pt = PieceType::Pawn;
                    break;
                case 'n': pt = PieceType::Knight; break;
                case 'b': pt = PieceType::Bishop; break;
                case 'r': pt = PieceType::Rook; break;
                case 'q': pt = PieceType::Queen; break;
                case 'k': pt = PieceType::King; break;
                default: return fail();
            }
            const Square sq = static_cast<Square>(rank * 8 + file);
            put_piece(c, pt, sq);
            file++;
        }
    }
    if (rank != 0 || file != 8) {
        return fail();
    }

    if (turn_part == "b") {
        side_to_move_ = Color::Black;
    } else if (turn_part == "w") {
        side_to_move_ = Color::White;
    } else {
        return fail();
    }

    if (popcount(pieces(Color::Black, PieceType::King)) != 1 ||
        popcount(pieces(Color::White, PieceType::King)) != 1) {
        return fail();
    }

    if (castling_part != "-") {
        for (char ch : castling_part) {
            switch (ch) {
                case 'K': castling_ |= CastlingRights::WhiteOO; break;
                case 'Q': castling_ |= CastlingRights::WhiteOOO; break;
                case 'k': castling_ |= CastlingRights::BlackOO; break;
                case 'q': castling_ |= CastlingRights::BlackOOO; break;
                default: return fail();
            }
        }
    }

    if (ep_part != "-") {
        if (ep_part.size() != 2 ||
            ep_part[0] < 'a' || ep_part[0] > 'h' ||
            (ep_part[1] != '3' && ep_part[1] != '6')) {
            return fail();
        }
        const int ep_file = ep_part[0] - 'a';
        const int ep_rank = ep_part[1] - '1';
        ep_square_ = static_cast<Square>(ep_rank * 8 + ep_file);
    }

    zobrist_key_ = 0;
    for (int c = 0; c < 2; ++c) {
        const Color color = static_cast<Color>(c);
        for (int pt = 0; pt < 6; ++pt) {
            const PieceType type = static_cast<PieceType>(pt);
            Bitboard bb = pieces(color, type);
            while (bb) {
                const Square sq = pop_lsb(bb);
                zobrist_key_ ^= zobrist::piece_key(color, type, sq);
            }
        }
    }
    if (side_to_move_ == Color::Black) {
        zobrist_key_ ^= zobrist::side_key();
    }
    zobrist_key_ ^= zobrist::castling_key(castling_);
    if (ep_square_ != NoSquare) {
        zobrist_key_ ^= zobrist::ep_key(ep_square_ % 8);
    }

    history_.clear();
    history_.push_back(zobrist_key_);

    return true;
}

void Position::set_from_fen(const std::string_view fen) {
    if (!try_set_from_fen(fen)) {
        throw std::invalid_argument("Invalid FEN string");
    }
}

std::string Position::to_string() const {
    constexpr std::string_view piece_chars = "PNBRQKpnbrqk";
    std::ostringstream out;

    out << "+---+---+---+---+---+---+---+---+\n";
    for (int rank = 7; rank >= 0; --rank) {
        for (int file = 0; file < 8; ++file) {
            Square sq = static_cast<Square>(rank * 8 + file);
            Color c = color_on(sq);
            PieceType pt = piece_on(sq);

            char symbol = ' ';
            if (c != Color::None && pt != PieceType::None) {
                int idx = static_cast<int>(pt) + (c == Color::Black ? 6 : 0);
                symbol = piece_chars[idx];
            }
            out << "| " << symbol << " ";
        }
        out << "| " << (rank + 1) << "\n+---+---+---+---+---+---+---+---+\n";
    }
    out << "  a   b   c   d   e   f   g   h\n";
    out << "Ход: " << (side_to_move_ == Color::White ? "Белые" : "Чёрные") << "\n";
    return out.str();
}

void Position::make_move(Move m) {
    const Color us = side_to_move_;
    const Color them = ~us;
    const PieceType moving_piece = piece_on(m.from);
    const PieceType captured_piece = piece_on(m.to);

    // Снимаем старые модификаторы состояния из хеша
    zobrist_key_ ^= zobrist::castling_key(castling_);
    if (ep_square_ != NoSquare) {
        zobrist_key_ ^= zobrist::ep_key(ep_square_ % 8);
    }

    if (moving_piece == PieceType::Pawn || captured_piece != PieceType::None) {
        halfmove_clock_ = 0;
    } else {
        ++halfmove_clock_;
    }

    if (m.is_en_passant) {
        const Square cap_sq = static_cast<Square>(us == Color::White ? m.to - 8 : m.to + 8);
        remove_piece(them, PieceType::Pawn, cap_sq);
        zobrist_key_ ^= zobrist::piece_key(them, PieceType::Pawn, cap_sq);
    } else if (captured_piece != PieceType::None) {
        remove_piece(them, captured_piece, m.to);
        zobrist_key_ ^= zobrist::piece_key(them, captured_piece, m.to);
    }

    remove_piece(us, moving_piece, m.from);
    zobrist_key_ ^= zobrist::piece_key(us, moving_piece, m.from);

    const PieceType placed_piece = (m.promotion != PieceType::None) ? m.promotion : moving_piece;
    put_piece(us, placed_piece, m.to);
    zobrist_key_ ^= zobrist::piece_key(us, placed_piece, m.to);

    if (m.is_castling) {
        switch (m.to) {
            case G1:
                remove_piece(Color::White, PieceType::Rook, H1);
                put_piece(Color::White, PieceType::Rook, F1);
                zobrist_key_ ^= zobrist::piece_key(Color::White, PieceType::Rook, H1);
                zobrist_key_ ^= zobrist::piece_key(Color::White, PieceType::Rook, F1);
                break;
            case C1:
                remove_piece(Color::White, PieceType::Rook, A1);
                put_piece(Color::White, PieceType::Rook, D1);
                zobrist_key_ ^= zobrist::piece_key(Color::White, PieceType::Rook, A1);
                zobrist_key_ ^= zobrist::piece_key(Color::White, PieceType::Rook, D1);
                break;
            case G8:
                remove_piece(Color::Black, PieceType::Rook, H8);
                put_piece(Color::Black, PieceType::Rook, F8);
                zobrist_key_ ^= zobrist::piece_key(Color::Black, PieceType::Rook, H8);
                zobrist_key_ ^= zobrist::piece_key(Color::Black, PieceType::Rook, F8);
                break;
            case C8:
                remove_piece(Color::Black, PieceType::Rook, A8);
                put_piece(Color::Black, PieceType::Rook, D8);
                zobrist_key_ ^= zobrist::piece_key(Color::Black, PieceType::Rook, A8);
                zobrist_key_ ^= zobrist::piece_key(Color::Black, PieceType::Rook, D8);
                break;
            default: break;
        }
    }

    ep_square_ = NoSquare;
    if (moving_piece == PieceType::Pawn) {
        const int diff = static_cast<int>(m.to) - static_cast<int>(m.from);
        if (diff == 16) {
            ep_square_ = static_cast<Square>(m.from + 8);
        } else if (diff == -16) {
            ep_square_ = static_cast<Square>(m.from - 8);
        }
    }

    auto revoke_castling_for_square = [&](Square sq) {
        switch (sq) {
            case E1: castling_ &= ~(WhiteOO | WhiteOOO); break;
            case H1: castling_ &= ~WhiteOO; break;
            case A1: castling_ &= ~WhiteOOO; break;
            case E8: castling_ &= ~(BlackOO | BlackOOO); break;
            case H8: castling_ &= ~BlackOO; break;
            case A8: castling_ &= ~BlackOOO; break;
            default: break;
        }
    };
    revoke_castling_for_square(m.from);
    revoke_castling_for_square(m.to);

    if (us == Color::Black) {
        ++fullmove_number_;
    }
    side_to_move_ = them;

    // Добавляем новые модификаторы состояния в хеш
    zobrist_key_ ^= zobrist::castling_key(castling_);
    if (ep_square_ != NoSquare) {
        zobrist_key_ ^= zobrist::ep_key(ep_square_ % 8);
    }
    zobrist_key_ ^= zobrist::side_key();

    history_.push_back(zobrist_key_);
}

bool Position::is_threefold_repetition() const {
    if (history_.size() < 5) { // Минимум 4 полухода между повторениями
        return false;
    }

    int count = 1; // Текущая позиция (последний элемент history_) уже считается 1 раз
    // Проверяем только позиции с момента последнего необратимого хода (halfmove_clock_),
    // шагая назад через 2 полухода (так как очередь хода должна совпадать).
    const int max_back = std::min(halfmove_clock_, static_cast<int>(history_.size()) - 1);
    const std::size_t current_idx = history_.size() - 1;

    for (int i = 2; i <= max_back; i += 2) {
        if (history_[current_idx - i] == zobrist_key_) {
            ++count;
            if (count >= 3) {
                return true;
            }
        }
    }
    return false;
}

} // namespace checkmate
