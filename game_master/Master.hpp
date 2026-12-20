#pragma once

#include <string>

class Master final {
    const std::string fileName;
    std::string fileData;

public:
    Master() = delete;
    Master(std::string _fileName);
    Master(Master&) = delete;
    Master(Master&&) = delete;
    void startGame();
    void stopGame();
    ~Master() = default;
};