#pragma once

#include "GameSession.hpp"
#include <optional>
#include <string_view>

/**
 * @file ServerConfig.hpp
 * @brief Конфигурация сервера ServerConfig и её загрузка из переменных окружения.
 */

namespace checkmate::net {

/**
 * @brief Параметры запуска шахматного сервера (порт и контроль времени партий).
 */
struct ServerConfig {
    unsigned short port = 5555; ///< Порт прослушивания TCP (по умолчанию 5555).
    TimeControl time_control{}; ///< Контроль времени партий (по умолчанию 5+0).

    /**
     * @brief Загружает конфигурацию из переменных окружения процесса.
     * @details Поддерживаемые переменные окружения:
     * - `CHESS_PORT` — целое число от 1 до 65535 (если не задана или пуста, используется 5555);
     * - `CHESS_TIME` — контроль времени в формате "M+S" или "M" (если не задана или пуста, используется 5+0).
     * При некорректном значении печатает диагностику в std::cerr.
     * @return Заполненный ServerConfig или std::nullopt, если хотя бы одна переменная окружения задана некорректно.
     */
    static std::optional<ServerConfig> from_env();

    /**
     * @brief Разбирает строку контроля времени в формате "M+S" (минуты + секунды инкремента) или "M" (без инкремента).
     * @param sv Строка для разбора, например "5+0", "3+2" или "10".
     * @return Структура TimeControl при успехе (минуты > 0, инкремент >= 0, числа целиком валидны), иначе std::nullopt.
     */
    static std::optional<TimeControl> parse_time_control(std::string_view sv);
};

} // namespace checkmate::net