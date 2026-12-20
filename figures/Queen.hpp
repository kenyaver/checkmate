#pragma once

#include "Figure.hpp"

class Queen final: FigureImpl {
public:
    using FigureImpl::FigureImpl;
    Queen() = delete;
    Position move() override final;
    std::vector<Position> getPossibleMove() override;
    ~Queen();
};