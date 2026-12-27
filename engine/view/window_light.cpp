#include "view/window_light.h"

#include <algorithm>

namespace beyond {

namespace {

//                             strong  hue                      on_warm                  spread  fades  water  flares  air    around_it  on_edges  around  pool
constexpr WindowLight kUsual{  1,      {1, 1, 1},               {0, 0, 0},               0.013f, 0,     0,     0,      0,     0,         0,        1,      1};
constexpr WindowLight kStorm{  2.3f,   {0.70f, 0.95f, 1.30f},   {0.25f, -0.03f, -0.29f}, 0.012f, 0.30f, 0.9f,  1.6f,   4.0f,  0.45f,     0.24f,    0.58f,  0.30f};

}  // namespace

const WindowLight& light_through(RoomWindow::Style style) { return RoomWindow::is_tall(style) ? kStorm : kUsual; }

const WindowLight& light_through(const RoomWindows& windows) {
    const bool is_tall = std::any_of(windows.all.begin(), windows.all.end(), [](const RoomWindow& window) { return RoomWindow::is_tall(window.style) && window.sunny; });
    return is_tall ? kStorm : kUsual;
}

}  // namespace beyond
