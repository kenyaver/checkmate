#pragma once

#include "Figure.hpp"

class Horse final: FigureImpl {
public:
    using FigureImpl::FigureImpl;
    Horse() = delete;
    Position move() override final;
    std::vector<Position> getPossibleMove() override;
    ~Horse();
};