#pragma once

#include <string>
#include <vector>

#include "common/common.hpp"

class Master final {
    const std::string fileName;
    std::string fileData;
    std::vector<Position> currentPositions;
public:
    Master() = delete;
    Master(std::string _fileName);
    Master(Master&) = delete;
    Master(Master&&) = delete;
    void startGame();
    void loadPositions();
    std::vector<Position> getCurrentPositions();
    void setCurrentPositions(std::vector<Position> newPositions);
    bool savePositions();
    void stopGame();
    ~Master() = default;
};