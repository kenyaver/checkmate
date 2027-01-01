/**
 * @file draws_test.cpp
 * @brief Тесты правил ничьей: недостаток материала, троекратное повторение позиции (Zobrist) и правило 50 ходов.
 */

#include "movegen.hpp"
#include "position.hpp"

#include <iostream>
#include <string_view>

namespace {

int failed_tests = 0; ///< Счётчик проваленных проверок (определяет код возврата main).

/**
 * @brief Проверяет условие теста и выводит в stdout результат [PASS] или [FAIL].
 * @param condition Проверяемое булево условие.
 * @param test_name Человекочитаемое название проверки для вывода в лог.
 */
void check(bool condition, std::string_view test_name) {
    if (condition) {
        std::cout << "[PASS] " << test_name << "\n";
    } else {
        std::cout << "[FAIL] " << test_name << "\n";
        ++failed_tests;
    }
}

/**
 * @brief Проверяет определение ничьей из-за недостатка материала (K vs K, K+N vs K, K+B vs K, однопольные слоны)
 * и продолжение игры при разнопольных слонах, двух конях и наличии пешки.
 */
void test_insufficient_material() {
    using namespace checkmate;
    Position pos;

    // 1. Король против короля (K vs K)
    pos.set_from_fen("8/8/8/4k3/8/8/3K4/8 w - - 0 1");
    check(get_game_status(pos) == GameStatus::DrawInsufficientMaterial, "Insufficient: K vs K");

    // 2. Король и конь против короля (K+N vs K)
    pos.set_from_fen("8/8/8/4k3/8/5N2/3K4/8 w - - 0 1");
    check(get_game_status(pos) == GameStatus::DrawInsufficientMaterial, "Insufficient: K+N vs K");

    // 3. Король и слон против короля (K+B vs K)
    pos.set_from_fen("8/8/8/4k3/8/5B2/3K4/8 w - - 0 1");
    check(get_game_status(pos) == GameStatus::DrawInsufficientMaterial, "Insufficient: K+B vs K");

    // 4. Однопольные слоны (оба на белых полях: c1 и f4) -> Ничья
    pos.set_from_fen("8/8/8/4k3/5b2/8/3K4/2B5 w - - 0 1");
    check(get_game_status(pos) == GameStatus::DrawInsufficientMaterial, "Insufficient: Same-colored bishops (c1 & f4)");

    // 5. Разнопольные слоны (белое поле c1 и чёрное поле e4) -> Игра продолжается
    pos.set_from_fen("8/8/8/4k3/4b3/8/3K4/2B5 w - - 0 1");
    check(get_game_status(pos) == GameStatus::InProgress, "Sufficient: Opposite-colored bishops (c1 & e4)");

    // 6. Два коня против короля (K+N+N vs K) -> Кооперативный мат возможен, не ничья
    pos.set_from_fen("8/8/8/4k3/8/4NN2/3K4/8 w - - 0 1");
    check(get_game_status(pos) == GameStatus::InProgress, "Sufficient: K+N+N vs K");

    // 7. Одна пешка на доске -> Игра продолжается
    pos.set_from_fen("8/8/8/4k3/8/8/3KP3/8 w - - 0 1");
    check(get_game_status(pos) == GameStatus::InProgress, "Sufficient: K+P vs K");
}

/**
 * @brief Проверяет правило троекратного повторения и корректность Zobrist-хеша:
 * повторение позиции при возврате коней, отсутствие повторения при потере прав на рокировку
 * и срабатывание ничьей только на третьем появлении позиции с одинаковыми правами.
 */
void test_threefold_repetition() {
    using namespace checkmate;
    Position pos;

    // 1. Классическое повторение прыжками коней из стартовой позиции
    pos.set_from_fen(Position::startFEN);
    const std::uint64_t initial_hash = pos.zobrist_key();

    // Цикл 1 (возвращаемся в стартовую позицию 2-й раз)
    pos.make_move(Move{G1, F3});
    pos.make_move(Move{G8, F6});
    pos.make_move(Move{F3, G1});
    pos.make_move(Move{F6, G8});

    check(pos.zobrist_key() == initial_hash, "Zobrist: hash matches after reversible knight moves");
    check(get_game_status(pos) == GameStatus::InProgress, "Repetition: 2nd occurrence is still InProgress");

    // Цикл 2 (возвращаемся в стартовую позицию 3-й раз)
    pos.make_move(Move{G1, F3});
    pos.make_move(Move{G8, F6});
    pos.make_move(Move{F3, G1});
    pos.make_move(Move{F6, G8});

    check(get_game_status(pos) == GameStatus::DrawThreefoldRepetition, "Repetition: 3rd occurrence triggers DrawThreefoldRepetition");

    // 2. Краевой случай: потеря прав на рокировку меняет Zobrist-ключ!
    // Белые могут рокироваться в длинную сторону (Q)
    pos.set_from_fen("4k3/8/8/8/8/8/8/R3K3 w Q - 0 1");
    const std::uint64_t hash_with_castling = pos.zobrist_key();

    // Ладья ходит a1-b1 и обратно b1-a1 -> право 'Q' потеряно!
    pos.make_move(Move{A1, B1});
    pos.make_move(Move{E8, D8});
    pos.make_move(Move{B1, A1});
    pos.make_move(Move{D8, E8});

    check(pos.zobrist_key() != hash_with_castling, "Zobrist: losing castling rights changes hash");
    check(get_game_status(pos) == GameStatus::InProgress, "Repetition: visual match with lost castling rights is NOT 2nd occurrence");

    // Повторяем цикл без прав на рокировку (2-е реальное появление позиции без прав)
    pos.make_move(Move{A1, B1});
    pos.make_move(Move{E8, D8});
    pos.make_move(Move{B1, A1});
    pos.make_move(Move{D8, E8});
    check(get_game_status(pos) == GameStatus::InProgress, "Repetition: 2nd occurrence without castling is still InProgress");

    // И только на 3-е появление позиции БЕЗ прав на рокировку фиксируется ничья
    pos.make_move(Move{A1, B1});
    pos.make_move(Move{E8, D8});
    pos.make_move(Move{B1, A1});
    pos.make_move(Move{D8, E8});
    check(get_game_status(pos) == GameStatus::DrawThreefoldRepetition, "Repetition: 3rd occurrence without castling triggers Draw");
}

/**
 * @brief Проверяет правило 50 ходов (100 полуходов без взятий и ходов пешек):
 * достижение 100 полуходов, сброс счётчика ходом пешки и приоритет мата над ничьёй на 100-м полуходе.
 */
void test_50_move_rule() {
    using namespace checkmate;
    Position pos;

    // 1. Позиция с 99 полуходами: тихий ход королём доводит счётчик до 100 -> Ничья
    pos.set_from_fen("8/8/8/4k3/8/8/3KP3/8 w - - 99 60");
    pos.make_move(Move{D2, C2});
    check(get_game_status(pos) == GameStatus::Draw50Moves, "50-move rule: 100th halfmove triggers Draw50Moves");

    // 2. Позиция с 99 полуходами: ход пешкой сбрасывает счётчик -> Игра продолжается
    pos.set_from_fen("8/8/8/4k3/8/8/3KP3/8 w - - 99 60");
    pos.make_move(Move{E2, E3});
    check(get_game_status(pos) == GameStatus::InProgress, "50-move rule: pawn move resets halfmove clock");

    // 3. Приоритет мата: 100-й полуход ставит мат -> Должен быть Checkmate, а не Draw50Moves
    pos.set_from_fen("7k/5Q2/6K1/8/8/8/8/8 w - - 99 70");
    pos.make_move(Move{F7, G7}); // Мат на g7!
    check(get_game_status(pos) == GameStatus::Checkmate, "50-move rule: checkmate on 100th halfmove takes priority over draw");
}

} // namespace

/**
 * @brief Запускает все группы тестов правил ничьей и выводит итоговый результат.
 * @return 0, если все проверки пройдены (failed_tests == 0), иначе 1.
 */
int main() {
    test_insufficient_material();
    test_threefold_repetition();
    test_50_move_rule();

    if (failed_tests == 0) {
        std::cout << "\nВсе тесты правил ничьих успешно пройдены!\n";
        return 0;
    } else {
        std::cout << "\nПровалено тестов: " << failed_tests << "\n";
        return 1;
    }
}
