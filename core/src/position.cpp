#include "bitboard.hpp"
#include "position.hpp"
#include "types.hpp"

#include <cctype>
#include <climits>
#include <sstream>

namespace checkmate {

    Position::Position() { set_from_fen(startFEN); }

    void Position::put_piece(Color c, PieceType pt, Square sq) {
        set_bit(by_color_[static_cast<int>(c)], sq);
        set_bit(by_type_[static_cast<int>(pt)], sq);
    }

    void Position::remove_piece(Color c, PieceType pt, Square sq) {
        clear_bit(by_color_[static_cast<int>(c)], sq);
        clear_bit(by_color_[static_cast<int>(pt)], sq);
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

    void Position::set_from_fen(const std::string_view fen) {
        by_color_.fill(0);
        by_type_.fill(0);

        side_to_move_ = Color::White;

        castling_ = CastlingRights::NoCastling;

        ep_square_ = NoSquare;

        halfmove_clock_ = 0;

        fullmove_number_ = 0;

        std::istringstream ss{std::string(fen)};
        std::string board_part, turn_part, castling_part, ep_part;
        ss >> board_part >> turn_part >> castling_part >> ep_part >> halfmove_clock_ >> fullmove_number_;

        int rank = 7;
        int file = 0;
        for(char ch: board_part) {
            if(ch == '/') {
                rank--;
                file = 0;
            } else if(std::isdigit(static_cast<unsigned char>(ch))) {
                file += ch - '0';
            } else {
                Color c = std::isupper(static_cast<unsigned char>(ch)) ? Color::White : Color::Black;
                PieceType pt = PieceType::None;

                switch(std::tolower(static_cast<unsigned char>(ch))) {
                    case 'p': pt = PieceType::Pawn; break;
                    case 'n': pt = PieceType::Knight; break;
                    case 'b': pt = PieceType::Bishop; break;
                    case 'r': pt = PieceType::Rook; break;
                    case 'q': pt = PieceType::Queen; break;
                    case 'k': pt = PieceType::King; break;
                }
                if(pt != PieceType::None) {
                    Square sq = static_cast<Square>(rank * 8 + file);
                    put_piece(c, pt, sq);
                }
                file++;
            }
        }

        side_to_move_ = (turn_part == "b") ? Color::Black : Color::White;

        for(char ch: castling_part) {
            switch (ch) {
                case 'K': castling_ |= CastlingRights::WhiteOO; break;
                case 'Q': castling_ |= CastlingRights::WhiteOOO; break;
                case 'k': castling_ |= CastlingRights::BlackOO; break;
                case 'q': castling_ |= CastlingRights::BlackOOO; break;
            }
        }

        if(ep_part != "-" and ep_part.size() == 2) {
            int ep_file = ep_part[0] - 'a';
            int ep_rank = ep_part[1] - '1';
            ep_square_ = static_cast<Square>(ep_rank * 8 + ep_file);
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

} // namespace checkmate
