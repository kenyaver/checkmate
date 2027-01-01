#pragma once

#include "bitboard.hpp"
#include "types.hpp"

#include <array>
#include <string>
#include <string_view>
#include <vector>

/**
 * @file position.hpp
 * @brief Класс Position — представление шахматной позиции на битбордах, загрузка FEN, применение ходов и Zobrist-хеширование.
 */

namespace checkmate {

/**
 * @brief Битовые флаги прав на рокировку.
 */
enum CastlingRights : std::uint8_t {
    NoCastling  = 0,                                       ///< Рокировки запрещены.
    WhiteOO     = 1 << 0,                                  ///< Короткая рокировка белых (O-O).
    WhiteOOO    = 1 << 1,                                  ///< Длинная рокировка белых (O-O-O).
    BlackOO     = 1 << 2,                                  ///< Короткая рокировка чёрных (o-o).
    BlackOOO    = 1 << 3,                                  ///< Длинная рокировка чёрных (o-o-o).
    AllCastling = WhiteOO | WhiteOOO | BlackOO | BlackOOO  ///< Разрешены все виды рокировок.
};

/**
 * @brief Представляет состояние шахматной доски и партии на базе битбордов.
 */
class Position {
public:
    /// Стандартная начальная позиция в нотации FEN.
    static constexpr std::string_view startFEN =
        "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";

    /**
     * @brief Создаёт объект позиции и инициализирует его начальной расстановкой.
     */
    Position();

    /**
     * @brief Устанавливает позицию из строки в нотации FEN.
     * @param fen Строка в формате FEN (4 или 6 полей).
     * @throws std::invalid_argument Если строка FEN некорректна.
     */
     void set_from_fen(std::string_view fen);

     /**
      * @brief Безопасно пытается загрузить позицию из FEN без изменения текущего состояния при ошибке.
      * @param fen Строка в формате FEN для проверки и загрузки.
      * @return true, если FEN валиден и позиция установлена, иначе false (при false состояние откатывается к исходному).
      */
     [[nodiscard]] bool try_set_from_fen(std::string_view fen);

    /**
     * @brief Возвращает битборд фигур указанного цвета и типа.
     * @param c Цвет фигур.
     * @param pt Тип фигур.
     * @return Битовая маска расположения запрошенных фигур.
     */
    Bitboard pieces(Color c, PieceType pt) const {
        return by_color_[static_cast<int>(c)] & by_type_[static_cast<int>(pt)];
    }

    /**
     * @brief Возвращает битборд всех фигур указанного цвета.
     * @param c Цвет фигур.
     * @return Битовая маска всех фигур стороны @p c.
     */
    Bitboard pieces(Color c) const {
        return by_color_[static_cast<int>(c)];
    }

    /**
     * @brief Возвращает битборд всех занятых клеток на доске (белые и чёрные фигуры вместе).
     * @return Битовая маска всех фигур на доске.
     */
    Bitboard occupied() const {
        return by_color_[0] | by_color_[1];
    }

    /**
     * @brief Определяет тип фигуры на заданной клетке.
     * @param sq Проверяемая клетка.
     * @return Тип фигуры или PieceType::None, если клетка пуста.
     */
    PieceType piece_on(Square sq) const;

    /**
     * @brief Определяет цвет фигуры на заданной клетке.
     * @param sq Проверяемая клетка.
     * @return Цвет фигуры или Color::None, если клетка пуста.
     */
    Color color_on(Square sq) const;

    /**
     * @brief Возвращает сторону, которой принадлежит право текущего хода.
     * @return Цвет активной стороны.
     */
    Color side_to_move() const { return side_to_move_; }

    /**
     * @brief Возвращает клетку, доступную для взятия на проходе.
     * @return Индекс битого поля или Square::NoSquare, если взятие на проходе невозможно.
     */
    Square ep_square() const { return ep_square_; }

    /**
     * @brief Возвращает текущую битовую маску прав на рокировку.
     * @return Комбинация флагов из enum CastlingRights.
     */
    std::uint8_t castling_rights() const { return castling_; }

    /**
     * @brief Применяет указанный ход к текущей позиции и обновляет состояние партии.
     * @details Обновляет битборды фигур, права на рокировку, поле взятия на проходе, счётчики ходов и передаёт очередь хода.
     * @param m Выполняемый ход.
     */
    void make_move(Move m);

    /**
     * @brief Формирует текстовое ASCII-представление текущей доски для отладки и вывода в консоль.
     * @return Строка с визуализацией доски и параметров позиции.
     */
    std::string to_string() const;

    /**
    * @brief дает доступ к копии Position::halfmove_clock_
    * @return копия Position::halfmove_clock_
    */
    int get_halfmove_clock() const { return halfmove_clock_; }

    /**
    * @brief Возвращает текущий 64-битный Zobrist-хеш позиции.
    * @return 64-битное значение Zobrist-хеша с учётом фигур, очереди хода, прав на рокировку и поля взятия на проходе.
    */
    std::uint64_t zobrist_key() const { return zobrist_key_; }

    /**
    * @brief Проверяет, встречалась ли текущая позиция в партии 3 или более раз.
    * @details Оптимизировано с помощью счётчика halfmove_clock_, так как после взятия или хода пешки
    * более ранние позиции повториться не могут.
    * @return true, если текущая позиция (включая очередь хода, права на рокировку и поле взятия на проходе) встретилась не менее трёх раз, иначе false.
    */
    bool is_threefold_repetition() const;

private:
    std::array<Bitboard, 6> by_type_{};  ///< Битборды фигур, сгруппированные по типу.
    std::array<Bitboard, 2> by_color_{}; ///< Битборды фигур, сгруппированные по цвету.

    Color side_to_move_ = Color::White;    ///< Сторона, делающая следующий ход.
    std::uint8_t castling_ = NoCastling;   ///< Текущие права на рокировку.
    Square ep_square_ = NoSquare;          ///< Клетка, доступная для взятия на проходе.
    int halfmove_clock_ = 0;               ///< Счётчик полуходов без взятий и ходов пешек (для правила 50 ходов).
    int fullmove_number_ = 1;              ///< Номер текущего полного хода партии.
    std::uint64_t zobrist_key_ = 0;       ///< Уникальный 64-битный хеш текущего состояния доски.
    std::vector<std::uint64_t> history_;  ///< История Zobrist-ключей всех сыгранных в партии позиций.

    /**
     * @brief Помещает фигуру указанного цвета и типа на заданную клетку.
     * @param c Цвет фигуры.
     * @param pt Тип фигуры.
     * @param sq Целевая клетка.
     */
    void put_piece(Color c, PieceType pt, Square sq);

    /**
     * @brief Удаляет фигуру указанного цвета и типа с заданной клетки.
     * @param c Цвет фигуры.
     * @param pt Тип фигуры.
     * @param sq Клетка, с которой снимается фигура.
     */
    void remove_piece(Color c, PieceType pt, Square sq);
};

} // namespace checkmate
