/**
 * @file ServerConfig.cpp
 * @brief Реализация разбора конфигурации сервера (ServerConfig::from_env, ServerConfig::parse_time_control).
 * @details Doxygen-документация методов ServerConfig находится в ServerConfig.hpp.
 */

#include "ServerConfig.hpp"

#include <charconv>
#include <chrono>
#include <cstdlib>
#include <iostream>

namespace checkmate::net {
namespace {

/**
 * @brief Вспомогательная функция строгого разбора целого числа из строкового представления.
 * @param sv Входная строка (должна целиком представлять целое число без пробелов и посторонних символов).
 * @param out Переменная, в которую записывается результат при успешном разборе.
 * @return true, если вся строка успешно преобразована в int без переполнения, иначе false.
 */
bool parse_int(std::string_view sv, int& out) {
    if (sv.empty()) {
        return false;
    }
    const auto [ptr, ec] = std::from_chars(sv.data(), sv.data() + sv.size(), out);
    return ec == std::errc() && ptr == sv.data() + sv.size();
}

} // namespace

std::optional<TimeControl> ServerConfig::parse_time_control(std::string_view sv) {
    const auto plus_pos = sv.find('+');
    int minutes = 0;
    int inc_sec = 0;

    if (plus_pos == std::string_view::npos) {
        if (!parse_int(sv, minutes) || minutes <= 0) {
            return std::nullopt;
        }
    } else {
        if (!parse_int(sv.substr(0, plus_pos), minutes) || minutes <= 0) {
            return std::nullopt;
        }
        if (!parse_int(sv.substr(plus_pos + 1), inc_sec) || inc_sec < 0) {
            return std::nullopt;
        }
    }

    TimeControl tc;
    tc.base_time = std::chrono::minutes(minutes);
    tc.increment = std::chrono::seconds(inc_sec);
    return tc;
}

std::optional<ServerConfig> ServerConfig::from_env() {
    ServerConfig cfg;

    if (const char* env_port = std::getenv("CHESS_PORT"); env_port != nullptr && *env_port != '\0') {
        int parsed_port = 0;
        if (!parse_int(env_port, parsed_port) || parsed_port < 1 || parsed_port > 65535) {
            std::cerr << "[Config Error] Некорректный CHESS_PORT='" << env_port
                      << "' (ожидается число 1..65535)\n";
            return std::nullopt;
        }
        cfg.port = static_cast<unsigned short>(parsed_port);
    }

    if (const char* env_time = std::getenv("CHESS_TIME"); env_time != nullptr && *env_time != '\0') {
        const auto parsed_tc = parse_time_control(env_time);
        if (!parsed_tc.has_value()) {
            std::cerr << "[Config Error] Некорректный CHESS_TIME='" << env_time
                      << "' (ожидается формат M+S, например 5+0 или 3+2)\n";
            return std::nullopt;
        }
        cfg.time_control = *parsed_tc;
    }

    return cfg;
}

} // namespace checkmate::net