#pragma once

#include <map>
#include <stdint.h>
#include <vector>

enum Color {
    WHITE,
    BlACk
};

using Position = std::map<uint8_t, uint8_t>;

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