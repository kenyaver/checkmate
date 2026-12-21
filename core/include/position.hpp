#pragma once

#include "bitboard.hpp"
#include "types.hpp"

#include <array>
#include <string>
#include <string_view>

namespace checkmate {
/*FEN - является распространенной формой нотации шахматной доски,
позволяющей уместить всю доску в сравнительно короткую строку*/

enum CastlingRights : std::uint8_t {
    NoCastling  = 0,
    WhiteOO     = 1 << 0, // Короткая рокировка белых (O-O)
    WhiteOOO    = 1 << 1, // Длинная рокировка белых (O-O-O)
    BlackOO     = 1 << 2, // Короткая рокировка чёрных (o-o)
    BlackOOO    = 1 << 3, // Длинная рокировка чёрных (o-o-o)
    AllCastling = WhiteOO | WhiteOOO | BlackOO | BlackOOO
};

class Position {
public:
    static constexpr std::string_view startFEN =
        "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";

    Position();

    void set_from_fen(std::string_view fen);

    Bitboard pieces(Color c, PieceType pt) const {
        return by_color_[static_cast<int>(c)] & by_type_[static_cast<int>(pt)];
    }

    Bitboard pieces(Color c) const {
        return by_color_[static_cast<int>(c)];
    }

    Bitboard occupied() const {
        return by_color_[0] | by_color_[1];
    }

    PieceType piece_on(Square sq) const;
    Color color_on(Square sq) const;

    Color side_to_move() const { return side_to_move_; }
    Square ep_square() const { return ep_square_; }
    std::uint8_t castling_rights() const { return castling_; }

    void make_move(Move m);

    std::string to_string() const;

private:
    std::array<Bitboard, 6> by_type_{};

    std::array<Bitboard, 2> by_color_{};

    Color side_to_move_ = Color::White;
    std::uint8_t castling_ = NoCastling;
    Square ep_square_ = NoSquare; // Клетка, доступная для взятия на проходе
    int halfmove_clock_ = 0;      // Счётчик полуходов для правила 50 ходов
    int fullmove_number_ = 1;     // Номер текущего хода

    void put_piece(Color c, PieceType pt, Square sq);
    void remove_piece(Color c, PieceType pt, Square sq);
};

} // namespace checkmate
