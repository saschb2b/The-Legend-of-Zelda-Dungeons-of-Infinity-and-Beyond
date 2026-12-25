#include "view/pools.h"

#include <cmath>
#include <cstddef>

namespace beyond {

Pools::Pools(float width, float height)
    : width_(width), columns_(static_cast<int>(std::ceil(width / kCell))), rows_(static_cast<int>(std::ceil(height / kCell))),
      cells_(static_cast<size_t>(columns_) * static_cast<size_t>(rows_)) {}

int Pools::index_of(float x, float y) const {
    const int column = static_cast<int>(std::floor(x / kCell)), row = static_cast<int>(std::floor(y / kCell));
    return column < 0 || row < 0 || column >= columns_ || row >= rows_ ? -1 : row * columns_ + column;
}

void Pools::set(float x, float y, Shows shows) {
    if (const int index = index_of(x, y); index >= 0) cells_[static_cast<size_t>(index)] = shows;
}

Pools::Shows Pools::at(float x, float y) const {
    const int index = index_of(x, y);
    return index < 0 ? kNothing : cells_[static_cast<size_t>(index)];
}

}  // namespace beyond
