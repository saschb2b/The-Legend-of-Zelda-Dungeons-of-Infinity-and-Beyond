#include "view/sand_cone.h"

#include <algorithm>
#include <cmath>

namespace beyond {

Vector SandCone::at(double around, double down) const {
    constexpr double kPi = 3.14159265358979;
    const double way = (2 * around - 1) * kPi, south = std::cos(way);
    // No heap is quite round, and its tip is a little worn.
    const double reach = wide() * (1 + 0.05 * std::sin(3 * way + seed) + 0.03 * std::sin(5 * way + 2.3 * seed));
    double far = down;
    // Where it meets the wall it ends.
    const double back = lean * high + out, meets = lean * high - reach * south;
    if (south < 0 && meets > 0) far *= std::min(back / meets, 1.0);
    const double worn = 0.07 * std::exp(-14 * far) * high;
    return {x + (half + reach * far) * std::sin(way), out + reach * far * south, std::max(high * (1 - far) - worn, 0.0)};
}

void SandCone::add_to(Modeller& to, const Modeller::Paint& paint) const {
    const bool fine = to.is_fine();
    to.surface(fine ? 20 : 12, fine ? 5 : 2, paint, [&](double around, double down) { return at(around, down); });
}

}  // namespace beyond
