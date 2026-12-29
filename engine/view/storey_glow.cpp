#include "view/storey_glow.h"

#include <algorithm>
#include <cmath>

namespace beyond {

namespace {
double smooth(double from, double to, double at) {
    const double part = std::clamp((at - from) / (to - from), 0.0, 1.0);
    return part * part * (3 - 2 * part);
}
}  // namespace

float StoreyGlow::Beat::at(double row) const {
    double now = static_cast<double>(part) - row * static_cast<double>(per_row);
    now -= std::floor(now);
    const double up = static_cast<double>(kUp), down = static_cast<double>(kDown);
    return rest + swell * static_cast<float>(smooth(0, up, now) * (1 - smooth(up, down, now)));
}

void StoreyGlow::update(const Here& here, int passed) {
    constexpr float kSettles = 1 / 70.0f;
    if (here.floor != floor_) *this = {}, floor_ = here.floor;
    clock_.steps += passed;
    clock_.is_still = here.is_still;
    const float most = kSettles * static_cast<float>(passed), calm = here.is_calm && !here.is_lair ? 1.0f : 0.0f;
    clock_.calm += std::clamp(calm - clock_.calm, -most, most);
    has_fought_ = has_fought_ || (here.is_lair && !here.is_calm);
    if (clock_.boss_gone >= 0) clock_.boss_gone += passed;
    else if (has_fought_ && here.is_lair && here.is_calm) clock_.boss_gone = 0;
}

}  // namespace beyond
