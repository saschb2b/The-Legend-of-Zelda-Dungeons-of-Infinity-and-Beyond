#include "view/openings.h"

#include <algorithm>
#include <cmath>

namespace beyond {

namespace {

constexpr float kWinds = 0.095f, kWindsFrom = 0.6f;  // as in cut_of (window_shaders.h)

// The basement (2): one of the arches right over the ledge is open to the yard of the castle (storey_basement.h). The storm stands in that, and its light is all there
// is in the yard. In the air one sees none of it: before the bricks its beams would be a waterfall, and the water that runs down there a cave behind that.
constexpr Opening kToTheYard = {
    {16, 8.5f, -12.5f, 0, 2, 5.5f}, 16, {},
    {5.33f, 0.7f}, {8.5f, 0.6f}, true,
    {45, 51.5f, true},
    true, true, false, 22,
    // strong  hue                     on_warm                  spread  fades  water  flares  air    around_it  on_edges  around  pool
    {3.1f,     {0.84f, 1.00f, 1.22f},  {0.25f, -0.03f, -0.29f}, 0.022f, 0.70f, 0.7f,  0.9f,  -1.0f,  0.35f,     0.24f,    1.20f,  1.05f},
    {1, 1, 1}, {1, 1, 1}, {1, 1, 1}, {}, false, false, 0, 1.6f, true,
};
// The prison (3): a passage behind bars (storey_prison.h). Behind one of its openings a shaft goes up to the yard, and grey light falls down. The lantern that goes by
// behind those in the north has much light for the stones around it. In the room one notices it from the corner of the eye.
constexpr Opening kToThePassage = {
    {11.5f, 7, -11, 0, 2, 5}, 5, {},
    {4.6f, 0.75f}, {0, 0}, false,
    {40, 28, true},
    false, true, true, 24,
    {4.4f,     {0.96f, 1.02f, 1.12f},  {0, 0, 0},               0.030f, 1.10f, 0,     0,      6.5f,  0.25f,     0.20f,    0.94f,  0.85f},
    {1, 1, 1}, {1, 1, 1}, {1, 1, 1}, {}, false, false, 0.42f, 1.6f, true,
};
// The sewers (5): an inlet of the street in one of the arches (storey_sewers.h). The first grey of the day falls through its seven bars, a sheet through every gap.
constexpr Opening kToTheStreet = {
    {17.5f, 16, -22, 0, 8.4f, 5.5f}, 17.5f, {},
    {4.375f, 0.5f}, {14.5f, 0.7f}, true,
    {1, 1, false, 0.3f},
    true, true, false, 22,
    {0.8f,     {1.00f, 1.03f, 0.84f},  {0.12f, -0.02f, -0.12f}, 0.020f, 0.30f, 0,     1.5f,   4.5f,  0,         0.24f,    0.84f,  0.72f},
    {0.22f, 0.29f, 0.28f}, {0.46f, 0.59f, 0.57f}, {1, 1, 1}, {}, false, false, 0, 0.45f, true, 0, 0, true, 0.5f,
};
// Lanmola's lair (7): a stone is gone from the wall in the east (storey_dunes.h). It is eight in the morning, and the sun stands 24 degrees high there. Its light goes
// far over the sand and catches the crests of its ripples. The hole is 13 wide and 29 high, but its wall is 11 thick, so not all of that light gets through.
static_assert(RoomWindow::kGap == 14);  // through_gap (window_shaders.h) and the ripple crests (relief_shaders.h)
constexpr Opening kToTheSun = {
    {5.5f, 12, -15, 0, 5, 5}, 0, {},
    {0, 0}, {0, 0}, false,
    {2.09f, 1, false, 0.40f},
    false, false, true, 9,
    {2.8f,     {1.50f, 1.04f, 0.56f},  {0, 0, 0},               0.010f, 0,     0,     0,      4.0f,  0,         0.30f,    1,      1},
    {1, 1, 1}, {1, 1, 1}, {1, 1, 1}, {}, false, false, 0, 1.6f, true, 0, 0, false, 0.26f,
};
// gap_sun() in relief_shaders.h relies on kToTheSun having no carried lantern (Passing.w == 0) or below-lake stained windows.
static_assert(kToTheSun.carried == 0.0f);
// The ruins (8): where nothing is left of the storey the sun of a late morning comes in over the ledge (storey_ruins.h). It stands high in the north, so this is
// one field on the floor. Its last 16 pixels lie below the crown of the tree beside it.
constexpr Opening kToTheWood = {
    {22.5f, 102, -104, 0, 0, 6}, 8, {},
    {0, 0}, {0, 0}, false,
    {0.39f, 1, false, 0.05f},
    true, false, false, 24,
    {1.90f,    {1.60f, 1.44f, 0.43f},  {0, 0, 0},               0.048f, 0,     0,     0,      0.68f, 0,         0.22f,    1.48f,  0.95f},
    {1, 1, 1}, {1, 1, 1}, {1, 1, 1}, {}, false, false, 0, 2.5f, true, 1,
};
// The Water Temple (9): an arch of glass, and behind it the lake (storey_temple.h). What its waves gather of the day lies as a net on everything. It falls to the side
// that the light of the windows below goes to, which the game has drawn, only more steeply.
constexpr Opening kToTheLake = {
    {17, 33, -36, 0, 6, 6}, 17, {},
    {8.5f, 0.30f}, {22, 0.29f}, true,
    {0.9f, 1, false, 0.45f},
    true, true, false, 11,
    {1.5f,     {0.91f, 1.18f, 0.77f},  {0.15f, -0.02f, -0.18f}, 0.014f, 0.35f, -0.7f, 0,      2.0f,  0.25f,     0.22f,    0.86f,  0.75f},
    {0.06f, 0.22f, 0.26f}, {0.13f, 0.43f, 0.48f}, {1, 1, 1}, {}, false, false, 0, 1.6f, true, 0, 0, true, 0.25f, 1.8f,
};
// lake_rows() in window_shaders.h relies on kToTheLake never carrying positive (rain-on-glass) water.
static_assert(kToTheLake.light.water <= 0.0f);
// Moldorm's tower (11): the rock is split, two pixels wide on the ledge and wider above that (fangs.h). It is four in the afternoon, cold and blue, and snow blows in.
constexpr Opening kToTheSnow = {
    {8, 37, -39, 0, 2, 5}, 17, {7, 34, 3.2f},
    {0, 0}, {0, 0}, false,
    {1, 1, false, 0.12f},
    true, true, false, 40,
    {1.6f,     {0.82f, 1.00f, 1.20f},  {0.15f, -0.02f, -0.18f}, 0.012f, 0.35f, 0,     0,      3.0f,  0.20f,     0.30f,    0.92f,  0.85f},
    {1, 1, 1}, {1, 1, 1}, {1, 1, 1}, {}, true, false, 0, 1.6f, true, 0, 0.55f,
};
// The fortress (12): the window of the castle's hall, half as wide, with a point, and of red and violet glass. The second storm stands behind it.
constexpr Opening kToTheSecondStorm = {
    {6, 31, -33, 2, 4, 3.5f}, 12, {},
    {4, 0.30f}, {6.2f, 0.34f}, false,
    {1, 1, false, 0.30f},
    true, true, false, 9,
    {1.9f,     {0.74f, 0.56f, 1.16f},  {0.10f, -0.02f, -0.10f}, 0.012f, 0.30f, 0.0f,  1.8f,   2.3f,  0.35f,     0.24f,    0.70f,  0.45f},
    {0.84f, 0.62f, 1.32f}, {0.36f, 0.28f, 0.72f}, {0.42f, 0.40f, 0.44f}, {0.42f, {1.42f, 0.30f, 0.22f}}, false, true, 0,
};

}  // namespace

float Opening::arch() const { return round > shape.half ? std::sqrt(round * round - (round - shape.half) * (round - shape.half)) : round; }

float Opening::outside_of(float across, float down) const {
    const float half = shape.half - (bend.within > 0 ? bend.narrows * std::clamp(1 - (shape.tall - down) / bend.within, 0.0f, 1.0f) : 0);
    const float aside = std::fabs(across - bend.sways * std::sin(kWinds * down + kWindsFrom)), corner = aside - half + round, up = arch() - shape.tall - down;
    return std::min(corner, up) > 0 ? std::hypot(corner, up) - round : std::max(aside - half, std::fabs(down) - shape.tall);
}

const Opening* opening_of(RoomWindow::Style style) {
    switch (style) {
        case RoomWindow::kYard: return &kToTheYard;
        case RoomWindow::kPassage: return &kToThePassage;
        case RoomWindow::kStreet: return &kToTheStreet;
        case RoomWindow::kGap: return &kToTheSun;
        case RoomWindow::kBreach: return &kToTheWood;
        case RoomWindow::kLake: return &kToTheLake;
        case RoomWindow::kCleft: return &kToTheSnow;
        case RoomWindow::kNarrow: return &kToTheSecondStorm;
        default: return nullptr;
    }
}

const Opening* opening_through(const RoomWindows& windows) {
    const auto found = std::find_if(windows.all.begin(), windows.all.end(), [](const RoomWindow& window) { return window.sunny && opening_of(window.style); });
    return found == windows.all.end() ? nullptr : opening_of(found->style);
}

}  // namespace beyond
