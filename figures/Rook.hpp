#pragma once

#include "Figure.hpp"

class Rook final: FigureImpl {
public:
    using FigureImpl::FigureImpl;
    Rook() = delete;
    Position move() override final;
    std::vector<Position> getPossibleMove() override;
    ~Rook();
};