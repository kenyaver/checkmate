#pragma once

#include "Figure.hpp"

class King final: FigureImpl {
public:
    using FigureImpl::FigureImpl;
    King() = delete;
    Position move() override final;
    std::vector<Position> getPossibleMove() override;
    ~King();
};