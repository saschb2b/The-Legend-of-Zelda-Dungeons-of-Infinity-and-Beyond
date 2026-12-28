#include "view/gleams.h"

#include "view/solids.h"

namespace beyond {

void add_gleam(std::vector<Corner>& corners, const Vector& middle, const Vector& aside, const Vector& up, PaintBox::Colour colour, double strong, bool shines) {
    add_gleam(corners, middle, aside, up, painted(colour, Matter::kShade, strong), shines);
}

void add_gleam(std::vector<Corner>& corners, const Vector& middle, const Vector& aside, const Vector& up, const Modeller::Paint& paint, bool shines) {
    for (int i = 0; i < 4; i++) {
        const double across = i % 2 ? 1 : -1, high = i / 2 ? -1 : 1;
        const Vector at = middle + aside * across + up * high;
        corners.push_back({static_cast<float>(at.x), static_cast<float>(at.y), static_cast<float>(at.z), body_colour(across, high, 255 * paint.light, static_cast<int>(Matter::kShade) | kGleams | (shines ? kLies : 0)),
                           static_cast<float>(paint.column), static_cast<float>(paint.row + Modeller::kPlain)});
    }
}

}  // namespace beyond
