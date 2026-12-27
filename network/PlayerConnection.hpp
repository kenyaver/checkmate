#pragma once
#include <asio.hpp>
#include <deque>

constexpr std::size_t kMaxLineLength = 512;

using asio::ip::tcp;

namespace checkmate::net {

struct PlayerConnection {
    tcp::socket socket;
    asio::streambuf read_buf{kMaxLineLength};
    std::deque<std::string> write_queue;

    explicit PlayerConnection(tcp::socket sock) : socket(std::move(sock)) {}
};

} // checkmate::net