#include "view/fitting.h"

#include <algorithm>
#include <cmath>

#include "view/camera.h"

namespace beyond {

namespace {
constexpr int kWidth = static_cast<int>(TiltedCamera::kWidth), kHeight = static_cast<int>(TiltedCamera::kHeight);
constexpr int kFewest = kLeastSteps * kHeight;  // rows of the scene
constexpr int kEnough = 1440;                   // rows that a lens in the lower qualities has to fill at most
constexpr double kFiner = 1.5, kFinest = 2160, kFinestAround = 2700;  // in the best quality: so many times more, and the most rows
}  // namespace

int steps_in(const Size& shown) {
    const double fits = std::min(static_cast<double>(shown.width) / kWidth, static_cast<double>(shown.height) / kHeight);
    return std::max(static_cast<int>(std::ceil(fits - 0.3)), kLeastSteps);
}

Fitting fit_to(const Size& shown, Quality quality, int steps, bool around, bool fine) {
    if (!is_full(quality)) {
        const int whole = std::min({steps, steps_in(shown), kPlainSteps});
        // An eye behind the player sees as far aside as the screen is wide.
        const Size scene{around ? static_cast<int>(std::lround(static_cast<double>(kHeight * whole) * shown.width / std::max(shown.height, 1))) : kWidth * whole, kHeight * whole};
        return {scene, shown.height > kEnough ? scene : shown};
    }
    const double part = std::min(static_cast<double>(steps) / steps_in(shown), 1.0), rows = std::max(shown.height * part, 1.0);
    double times = std::max(std::ceil(kFewest / rows), 1.0);
    // Where the pixels are so small that it takes even more to make them smoother, nobody sees it.
    if (quality == Quality::kBest) times *= around ? std::clamp((fine && part == 1 ? kFinestAround : kFinest) / (rows * times), 1.0, kFiner) : rows * times * kFiner <= kFinest ? kFiner : 1;
    const auto pixels = [&](int side) { return std::max(static_cast<int>(std::lround(side * part * times)), 1); };
    return {{pixels(shown.width), pixels(shown.height)}, shown};
}

Size not_too_long(const Size& window) {
    constexpr int kMost = 8;  // times as wide as it is high, or the other way round
    const int width = std::max(window.width, 1), height = std::max(window.height, 1);
    return {std::min(width, kMost * height), std::min(height, kMost * width)};
}

TiltedCamera::Sides sides_of(const Placing& placing, const Size& scene) {
    if (placing.shown.width <= 0 || placing.shown.height <= 0 || scene.width <= 0 || scene.height <= 0) return {};
    const auto side = [&](int bar, int whole, int pixels, double game, double most) {
        const double needed = std::min(static_cast<double>(std::max(bar, 0)) / whole * game, most), fine = pixels / game;
        return std::ceil(needed * fine - 0.001) / fine;
    };
    const Size &all = placing.window, &shown = placing.shown;
    const auto across = [&](int bar) { return side(bar, shown.width, scene.width, TiltedCamera::kWidth, Placing::kMostBeside); };
    const auto down = [&](int bar, double most) { return side(bar, shown.height, scene.height, TiltedCamera::kHeight, most); };
    return {across(placing.left), down(placing.top, Placing::kMostAbove), across(all.width - placing.left - shown.width), down(all.height - placing.top - shown.height, Placing::kMostBeside)};
}

}  // namespace beyond
