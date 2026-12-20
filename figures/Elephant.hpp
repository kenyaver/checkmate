#pragma once

#include "Figure.hpp"

class Elephant final: FigureImpl {
public:
    using FigureImpl::FigureImpl;
    Elephant() = delete;
    Position move() override final;
    std::vector<Position> getPossibleMove() override;
    ~Elephant();
};