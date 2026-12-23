// Numbers from 0 to 1 that belong to a place, always the same.
#pragma once

#include <cmath>

#include "view/chance.h"

namespace beyond {

class Own {
public:
    Own(double x, double y) : x_(static_cast<int>(std::floor(x * 4))), y_(static_cast<int>(std::floor(y * 4))) {}
    double operator()(int which) const { return chance(x_, y_, 230 + which); }
    double between(int which, double least, double most) const { return least + (most - least) * (*this)(which); }

private:
    const int x_, y_;
};

}  // namespace beyond
