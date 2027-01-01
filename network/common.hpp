#pragma once

#include "movegen.hpp"

#include <asio.hpp>

/**
 * @file common.hpp
 * @brief Общие сетевые утилиты: корректное закрытие сокета и сериализация статуса партии в строку протокола.
 */

/// @brief Псевдоним типа TCP из Asio для краткости записи сетевых типов.
using asio::ip::tcp;

namespace checkmate::net {

/**
 * @brief Корректно и безопасно закрывает TCP-сокет (shutdown в обе стороны + close).
 * @details Если сокет уже закрыт, функция сразу возвращается. Ошибки shutdown/close игнорируются (не выбрасываются).
 * @param sock Ссылка на закрываемый TCP-сокет.
 */
void close_socket(tcp::socket& sock);

/**
 * @brief Преобразует статус партии в строковый код результата для сетевого протокола.
 * @details Возвращаемые значения: "checkmate_white" (победили белые), "checkmate_black" (победили чёрные),
 * "stalemate", "draw_50_moves", "draw_insufficient_material", "draw_threefold_repetition", "in_progress".
 * @note При мате суффикс обозначает победителя: поскольку мат ставится стороне, чья очередь хода (@p side_to_move),
 * победителем является противоположная сторона.
 * @param status Статус партии, полученный из get_game_status().
 * @param side_to_move Сторона, чья очередь хода в текущей позиции (матуемая сторона при status == Checkmate).
 * @return Строковое представление результата партии.
 */
std::string status_to_string(checkmate::GameStatus status, checkmate::Color side_to_move);

} // namespace checkmate::net
