/**
 * @file perft_test.cpp
 * @brief Тесты корректности генератора ходов методом Perft (Performance Test, число узлов дерева легальных ходов на заданную глубину).
 */

#include "movegen.hpp"
#include "position.hpp"

#include <chrono>
#include <cstdint>
#include <iostream>
#include <string_view>
#include <vector>

namespace {

/**
 * @brief Рекурсивно считает число листовых узлов дерева всех легальных последовательностей ходов на глубину depth (Perft).
 * @param pos Исходная позиция для перебора.
 * @param depth Глубина перебора в полуходах (при depth == 0 возвращается 1).
 * @return Количество узлов на заданной глубине дерева перебора.
 */
std::uint64_t perft(const checkmate::Position& pos, int depth) {
    if (depth == 0) {
        return 1ULL;
    }

    const std::vector<checkmate::Move> moves = checkmate::generate_legal_moves(pos);
    if (depth == 1) {
        return static_cast<std::uint64_t>(moves.size());
    }

    std::uint64_t nodes = 0;
    for (const checkmate::Move& m : moves) {
        checkmate::Position next_pos = pos;
        next_pos.make_move(m);
        nodes += perft(next_pos, depth - 1);
    }

    return nodes;
}

/**
 * @brief Описание одного эталонного теста Perft.
 */
struct PerftCase {
    std::string_view name;          ///< Человекочитаемое название тестового набора и глубины.
    std::string_view fen;           ///< Начальная позиция в формате FEN.
    int depth;                      ///< Глубина перебора (количество полуходов).
    std::uint64_t expected_nodes;   ///< Эталонное (ожидаемое) количество узлов на этой глубине.
};

} // namespace

/**
 * @brief Запускает набор стандартных Perft-позиций (Startpos, Kiwipete, Position 3, Position 4), сравнивает число узлов с эталоном и замеряет время.
 * @return 0, если все тесты дали ожидаемое количество узлов, иначе 1.
 */
int main() {
    using namespace checkmate;

    const std::vector<PerftCase> tests = {
        {"Startpos (depth 1)", Position::startFEN, 1, 20},
        {"Startpos (depth 2)", Position::startFEN, 2, 400},
        {"Startpos (depth 3)", Position::startFEN, 3, 8902},
        {"Startpos (depth 4)", Position::startFEN, 4, 197281},

        {"Kiwipete (depth 1)", "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1", 1, 48},
        {"Kiwipete (depth 2)", "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1", 2, 2039},
        {"Kiwipete (depth 3)", "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1", 3, 97862},

        {"Position 3 (depth 4)", "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1", 4, 43238},
        {"Position 4 (depth 3)", "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1", 3, 9467},
    };

    bool all_passed = true;

    for (const auto& t : tests) {
        Position pos;
        pos.set_from_fen(t.fen);

        const auto start = std::chrono::steady_clock::now();
        const std::uint64_t actual = perft(pos, t.depth);
        const auto end = std::chrono::steady_clock::now();

        const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();

        if (actual == t.expected_nodes) {
            std::cout << "[PASS] " << t.name << " -> " << actual
                      << " узлов (" << ms << " мс)\n";
        } else {
            std::cout << "[FAIL] " << t.name << " -> ожидалось: " << t.expected_nodes
                      << ", получено: " << actual << "\n";
            all_passed = false;
        }
    }

    return all_passed ? 0 : 1;
}