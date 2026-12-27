#pragma once

#include "movegen.hpp"

#include <asio.hpp>

using asio::ip::tcp;

namespace checkmate::net {

void close_socket(tcp::socket& sock);

std::string status_to_string(checkmate::GameStatus status, checkmate::Color side_to_move);

} // namespace checkmate::net
