#include "view/light_shares.h"

#include <algorithm>
#include <cmath>

#include "view/window_light.h"

namespace beyond {

namespace {

float brightness(const Colour& colour) { return 0.30f * colour.red + 0.59f * colour.green + 0.11f * colour.blue; }

}  // namespace

float SunPicture::size() const {
    const float turned = std::fabs(turn[0] * turn[3] - turn[1] * turn[2]);
    return turned < 0.001f ? 0 : 4 * half * tall / turned;
}

float SunPicture::outside(float at_x, float at_y) const {
    const float from_x = at_x - x, from_y = at_y - y;
    return std::max(std::fabs(from_x * turn[0] + from_y * turn[1]) - half, std::fabs(from_x * turn[2] + from_y * turn[3]) - tall);
}

SunPicture picture_of(const Sunlight& light, int window, float floor) {
    constexpr float kThroughLeaves = 0.6f;
    const Sunlight::Pane& pane = light.panes[window];
    const RoomWindow::Shape& shape = shape_of(light.style);
    const float fallen = pane.z - floor;
    SunPicture picture;
    if (fallen <= 0) return picture;
    const float grown = 1 + light.near * fallen;
    picture.x = pane.x - light.across * floor;
    picture.y = pane.y - light.down * floor;
    std::copy(std::begin(pane.turn), std::end(pane.turn), picture.turn);
    picture.half = shape.half * grown;
    picture.tall = shape.tall * grown;
    picture.part = std::max(1 - light_through(light.style).fades * fallen / 100, 0.0f) * (RoomWindow::has_leaves(light.style) ? kThroughLeaves : 1);
    return picture;
}

void SunOnFloor::add(const Sunlight& sunlight, const Colour& sun, float floor) {
    for (int i = 0; i < sunlight.count && count < Sunlight::kMost; i++) {
        const SunPicture picture = picture_of(sunlight, i, floor);
        const float bright = picture.part * brightness(sun);
        if (bright <= 0) continue;
        pictures[count] = picture;
        light[count++] = bright;
    }
    thrown = std::max(thrown, thrown_around(sunlight, sun));
}

float SunOnFloor::by_fires(float x, float y, float flames) const {
    constexpr float kNear = 24, kFar = 88, kOfDay = 0.15f, kEver = 0.05f;  // as in window_shaders.h and shaders.h
    if (count == 0) return 1;
    float away = kFar;
    for (int i = 0; i < count; i++) away = std::min(away, pictures[i].outside(x, y));
    const float far = std::clamp((away - kNear) / (kFar - kNear), 0.0f, 1.0f), day = kOfDay * thrown * thrown * (1 - far * far * (3 - 2 * far)), theirs = flames + kEver;
    // The soft light at a place has the one colour of whatever gives most of it there, so a weak light has less of it than its part.
    return theirs * theirs / (theirs * theirs + day * day);
}

float left_by_day(float share, float light, float part, float day) {
    const float beside = share * light / std::max(light + kDaylight * part * day, 0.01f), seen = std::clamp((beside - kFaintShare) / (kPlainShare - kFaintShare), 0.0f, 1.0f);
    return 1 - part * (1 - seen * seen * (3 - 2 * seen));
}

float thrown_around(const Sunlight& light, const Colour& sun) {
    constexpr float kMuch = 2400;  // in pixels of a floor as bright as 1
    float most = 0;
    for (int i = 0; i < light.count; i++) {
        const SunPicture picture = picture_of(light, i, 0);
        most = std::max(most, picture.size() * picture.part);
    }
    return std::min(most * brightness(sun) / (light.near > 0 ? kMuch * kDaylight : kMuch), 1.0f);
}

}  // namespace beyond
