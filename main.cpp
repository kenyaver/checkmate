/**
 * @file main.cpp
 * @brief Демонстрационная консольная программа: применяет несколько ходов к начальной позиции и выводит доску.
 */

#include "position.hpp"

#include <iostream>

/**
 * @brief Точка входа демонстрационного приложения.
 * @details Создаёт начальную позицию, выполняет ходы e2e4, e7e5, g1f3 и печатает ASCII-диаграмму доски в stdout.
 * @return Код возврата 0 (успешное завершение).
 */
int main() {
    checkmate::Position pos;
    pos.make_move({checkmate::E2, checkmate::E4});
    pos.make_move({checkmate::E7, checkmate::E5});
    pos.make_move({checkmate::G1, checkmate::F3});

    std::cout << pos.to_string();
    return 0;
}