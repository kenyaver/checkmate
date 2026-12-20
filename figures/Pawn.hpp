#pragma once

#include "Figure.hpp"

class Pawn final: FigureImpl {
public:
    using FigureImpl::FigureImpl;
    Pawn() = delete;
    Position move() override final;
    std::vector<Position> getPossibleMove() override;
    ~Pawn();
};