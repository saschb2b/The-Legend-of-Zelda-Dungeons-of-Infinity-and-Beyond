#include "view/signs.h"

#include <algorithm>
#include <cmath>

#include "view/shown_part.h"

namespace beyond {

void Signs::clear() {
    signs_.clear();
    last_.clear();
}

void Signs::begin(int passed, double pixel) {
    std::swap(signs_, last_);
    signs_.clear();
    if (pixel != pixel_) last_.clear();
    pixel_ = pixel;
    passed_ = std::max(passed, 1);
}

// As the scripts round it (NovaUI_BeginSign), or the sign would be one pixel off from time to time.
Graphics::Shift Signs::shift_of(const Sign& sign, float early) {
    const auto way = [&](double from, double step) { return static_cast<int>(std::nearbyint(from - step * static_cast<double>(early)) - std::nearbyint(from)); };
    return {way(sign.left, sign.across), way(sign.top, sign.down)};
}

Graphics::Shift Signs::add(int whose, int which, const Box& box, float early) {
    Sign sign{whose, which, box.left, box.top, box.left + box.width / 2, box.top + box.height / 2};
    const auto last = std::find_if(last_.begin(), last_.end(), [&](const Sign& one) { return one.whose == whose && one.which == which; });
    if (last != last_.end()) {
        const double across = (sign.middle - last->middle) / passed_, down = (sign.row - last->row) / passed_;
        if (std::hypot(across, down) <= static_cast<double>(kFurthestStep) * pixel_) {
            sign.across = across;
            sign.down = down;
        }
    }
    signs_.push_back(sign);
    return shift_of(sign, early);
}

const std::vector<Graphics::Shift>& Signs::look_back(float early) {
    shifts_.clear();
    for (const Sign& sign : signs_) shifts_.push_back(shift_of(sign, early));
    return shifts_;
}

size_t Signs::memory() const { return (signs_.size() + last_.size()) * sizeof(Sign) + shifts_.size() * sizeof(Graphics::Shift); }

}  // namespace beyond
