#include "view/fitting.h"

#include <algorithm>
#include <cmath>

#include "view/camera.h"

namespace beyond {

namespace {
constexpr int kWidth = static_cast<int>(TiltedCamera::kWidth), kHeight = static_cast<int>(TiltedCamera::kHeight);
constexpr int kFewest = kLeastSteps * kHeight;  // rows of the scene
constexpr int kEnough = 1440;                   // rows that a lens in the lower qualities has to fill at most
constexpr double kFiner = 1.5, kFinest = 2160;  // in the best quality: so many times more, and the most rows
}  // namespace

int steps_in(const Size& shown) {
    const double fits = std::min(static_cast<double>(shown.width) / kWidth, static_cast<double>(shown.height) / kHeight);
    return std::max(static_cast<int>(std::ceil(fits - 0.3)), kLeastSteps);
}

Fitting fit_to(const Size& shown, Quality quality, int steps) {
    if (!is_full(quality)) {
        const int whole = std::min({steps, steps_in(shown), kPlainSteps});
        const Size scene{kWidth * whole, kHeight * whole};
        return {scene, shown.height > kEnough ? scene : shown};
    }
    const double part = std::min(static_cast<double>(steps) / steps_in(shown), 1.0), rows = std::max(shown.height * part, 1.0);
    double times = std::max(std::ceil(kFewest / rows), 1.0);
    // Where the pixels are so small that it takes even more to make them smoother, nobody sees it.
    if (quality == Quality::kBest && rows * times * kFiner <= kFinest) times *= kFiner;
    const auto pixels = [&](int side) { return std::max(static_cast<int>(std::lround(side * part * times)), 1); };
    return {{pixels(shown.width), pixels(shown.height)}, shown};
}

}  // namespace beyond
