#pragma once

#include <vector>

#include "common/common.hpp"

class FigureImpl {
protected:
    FigureImpl(Color color, Position startPosition);
    Color color;
    Position position;
    virtual Position move() = 0;
    virtual std::vector<Position> getPossibleMove() = 0;
public:
    FigureImpl() = delete;
    FigureImpl(FigureImpl&) = delete;
    FigureImpl(FigureImpl&&) = delete;
    ~FigureImpl() = delete;
};