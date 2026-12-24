#include "view/meadow.h"

#include <algorithm>
#include <cmath>

#include "view/meadow_pictures.h"

namespace beyond {

namespace {
uint32_t whole(double value, int most) { return static_cast<uint32_t>(std::clamp<long>(std::lround(value), 0, most)); }
}  // namespace

// The shader takes them apart in the same order (kMeadowCorner).
void MeadowCard::add_to(std::vector<Corner>& corners) const {
    const uint32_t size = whole(wide * 8, 63) | whole(high * 8, 127) << 6 | whole(number * 63, 63) << 13;
    const uint32_t colour = whole(hue * 255, 255) | whole(light * 255, 255) << 8 | whole(lean * 16 + 128, 255) << 16;
    const int picture = MeadowPictures::find(*this);
    for (uint32_t i = 0; i < 4; i++) {
        const uint32_t shape = static_cast<uint32_t>(kind) | i << 3 | static_cast<uint32_t>(std::clamp(count, 1, 8) - 1) << 5;
        corners.push_back({static_cast<float>(x), static_cast<float>(y), static_cast<float>(z), colour | shape << 24, static_cast<float>(size),
                           static_cast<float>(-1 - 2 * picture - (mirrored ? 1 : 0))});
    }
}

Props::Range Meadow::between(Layer layer, double from, double to) const {
    if (starts.empty()) return {};
    const auto row_of = [&](double at) { return static_cast<int>(std::clamp(std::ceil((at - top) / kRow), 0.0, static_cast<double>(rows))); };
    const int start = row_of(from), stop = std::max(row_of(to), start);
    const uint32_t* const first = starts.data() + layer * rows;
    return {first[start], first[stop] - first[start]};
}

Props::Range Meadow::in_row(Layer layer, int row) const {
    if (starts.empty() || row < 0 || row >= rows) return {};
    const uint32_t* const first = starts.data() + layer * rows + row;
    return {first[0], first[1] - first[0]};
}

}  // namespace beyond
