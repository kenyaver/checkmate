#include "position.hpp"

#include <iostream>

int main() {
    checkmate::Position pos;
    pos.make_move({checkmate::E2, checkmate::E4});
    pos.make_move({checkmate::E7, checkmate::E5});
    pos.make_move({checkmate::G1, checkmate::F3});

    std::cout << pos.to_string();
    return 0;
}