#include "view/strikes.h"

#include <algorithm>
#include <cmath>

#include "view/passed.h"

namespace beyond {

void Strikes::tell(const Strike& strike) {
    constexpr size_t kKept = 32;  // Nobody may be drawing.
    const auto found = std::find_if(told_.begin(), told_.end(), [&](const Strike& other) { return other.who == strike.who; });
    if (found != told_.end()) *found = strike;
    else if (told_.size() < kKept) told_.push_back(strike);
}

bool Strikes::place_on_edge(const TiltedCamera::Follow& eye, double x, double y, double z, double& across, double& up) {
    constexpr double kDegree = 3.14159265358979323846 / 180, kWide = 7, kLeast = 6;  // so much of somebody has to be in the picture, and so near nobody is seen
    const double turned_sine = std::sin(eye.turn * kDegree), turned_cosine = std::cos(eye.turn * kDegree), sine = std::sin(eye.down * kDegree), cosine = std::cos(eye.down * kDegree);
    const double east = x - eye.x, south = y - eye.y, over = z - eye.z, along = east * turned_sine - south * turned_cosine;
    const double far = along * cosine - over * sine + eye.away, half = std::tan(eye.view / 2 * kDegree);
    const double right = (east * turned_cosine + south * turned_sine) / (half * eye.aspect), high = (along * sine + over * cosine) / half;
    if (far > kLeast && std::fabs(right) < far + kWide && std::fabs(high) < far + kWide) return false;
    const double most = std::max({std::fabs(right), std::fabs(high), 1e-6});
    across = right / most;
    up = high / most;
    return true;
}

void Strikes::update(const TiltedCamera::Follow& eye, double there, int passed) {
    constexpr double kComes = 0.16, kGoes = 0.09, kMoves = 0.2, kGone = 0.004;
    for (Shown& shown : shown_) {
        const auto told = std::find_if(told_.begin(), told_.end(), [&](const Strike& strike) { return strike.who == shown.who; });
        double across = 0, up = 0, much = 0;
        if (told != told_.end() && place_on_edge(eye, told->x, told->y, told->height, across, up)) {
            // Along the edge, and never through the picture
            shown.across += (across - shown.across) * eased(kMoves, passed);
            shown.up += (up - shown.up) * eased(kMoves, passed);
            const double most = std::max({std::fabs(shown.across), std::fabs(shown.up), 1e-6});
            shown.across /= most, shown.up /= most;
            much = static_cast<double>(told->near) * there;
        }
        shown.much += static_cast<float>((much - static_cast<double>(shown.much)) * eased(much > static_cast<double>(shown.much) ? kComes : kGoes, passed));
    }
    shown_.erase(std::remove_if(shown_.begin(), shown_.end(), [](const Shown& shown) { return static_cast<double>(shown.much) < kGone; }), shown_.end());
    for (const Strike& strike : told_) {
        double across = 0, up = 0;
        const bool is_known = std::any_of(shown_.begin(), shown_.end(), [&](const Shown& shown) { return shown.who == strike.who; });
        if (is_known || !place_on_edge(eye, strike.x, strike.y, strike.height, across, up)) continue;
        const float much = static_cast<float>(static_cast<double>(strike.near) * there * eased(kComes, passed));
        if (static_cast<double>(much) >= kGone) shown_.push_back({strike.who, across, up, much, strike.shines});
    }
    std::stable_sort(shown_.begin(), shown_.end(), [](const Shown& a, const Shown& b) { return a.much > b.much; });
    told_.clear();
}

bool Strikes::edges(Edge (&edges)[kMost]) const {
    constexpr float kShade = 0.62f, kLight = 0.5f;  // at most
    for (size_t i = 0; i < kMost; i++) {
        edges[i] = {};
        if (i >= shown_.size()) continue;
        const Shown& shown = shown_[i];
        edges[i] = {static_cast<float>(0.5 + shown.across / 2), static_cast<float>(0.5 - shown.up / 2), shown.shines ? 0 : kShade * shown.much, shown.shines ? kLight * shown.much : 0};
    }
    return !shown_.empty();
}

Strikes::Cast Strikes::cast(const Edge (&edges)[kMost], float x, float y, float wider) {
    constexpr float kNarrow = 15, kShade[3] = {0.16f, 0.18f, 0.28f}, kFire[3] = {1, 0.50f, 0.18f};
    Cast all;
    for (const Edge& edge : edges) {
        const float across = (x - edge.x) * wider, down = y - edge.y, near = std::exp(-(across * across + down * down) * kNarrow);
        for (int i = 0; i < 3; i++) {
            const float times = 1 + (kShade[i] - 1) * near * edge.shade;
            all.times[i] *= times;
            all.plus[i] = all.plus[i] * times + kFire[i] * near * edge.light;
        }
    }
    return all;
}

}  // namespace beyond
