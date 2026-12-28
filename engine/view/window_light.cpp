#include "view/window_light.h"

#include <algorithm>

#include "view/openings.h"

namespace beyond {

namespace {

//                             strong  hue                      on_warm                  spread  fades  water  flares  air    around_it  on_edges  around  pool
constexpr WindowLight kUsual{  1,      {1, 1, 1},               {0, 0, 0},               0.013f, 0,     0,     0,      0,     0,         0,        1,      1};
constexpr WindowLight kStorm{  2.3f,   {0.70f, 0.95f, 1.30f},   {0.25f, -0.03f, -0.29f}, 0.012f, 0.30f, 0.9f,  1.6f,   4.0f,  0.45f,     0.24f,    0.58f,  0.30f};

}  // namespace

const WindowLight& light_through(RoomWindow::Style style) {
    const Opening* const opening = opening_of(style);
    return opening ? opening->light : RoomWindow::is_tall(style) ? kStorm : kUsual;
}

Colour soft_through(RoomWindow::Style style) {
    constexpr Colour kSky{0.44f, 0.57f, 0.80f}, kWater{0.24f, 0.46f, 0.50f};
    constexpr float kOfStorey = 0.45f;
    const Opening* const opening = opening_of(style);
    return opening ? opening->light.hue * kOfStorey : style == RoomWindow::kStained ? kWater : kSky;
}

const WindowLight& light_through(const RoomWindows& windows) {
    const auto tall = std::find_if(windows.all.begin(), windows.all.end(), [](const RoomWindow& window) { return RoomWindow::is_tall(window.style) && window.sunny; });
    return tall == windows.all.end() ? kUsual : light_through(tall->style);
}

}  // namespace beyond
