#pragma once

#include "GameSession.hpp"
#include <optional>
#include <string_view>

namespace checkmate::net {

struct ServerConfig {
    unsigned short port = 5555;
    TimeControl time_control{};

    static std::optional<ServerConfig> from_env();
    static std::optional<TimeControl> parse_time_control(std::string_view sv);
};

} // namespace checkmate::net