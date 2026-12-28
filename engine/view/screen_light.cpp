#include "view/screen_light.h"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "view/arcade_scenes.h"
#include "view/camera.h"
#include "view/cells.h"
#include "view/shader_tools.h"
#include "view/things.h"

namespace beyond {

namespace {

constexpr ScreenLight::Glass kGlasses[] = {
    {ThingShape::kCabinet, {12, -6.2, 25.4}, {7.2, 1.6, 6}, -1, 15, 34},
    {ThingShape::kPokerCabinet, {11.5, -18, 24.7}, {5.9, 1.7, 4.2}, -7.9, 15, 30, 0.85f, 1.2f, 4},  // it lies as far as the seat of the stool
    {ThingShape::kTelevision, {16.3, -9.1, 15.8}, {6.2, 0.6, 7.7}, -7, 16, 32},
    {ThingShape::kRacer, {16, -10.8, 27.5}, {12.6, 2.8, 9.5}, -2, 20, 52},
    {ThingShape::kPinball, {12, -15, 18.6}, {9.3, 11.8, 3.2}, -1, 14, 30},
    {ThingShape::kBallRain, {8, -7.3, 25}, {5.8, 2.5, 12.8}, -1, 11, 30},
    {ThingShape::kDanceStage, {40, -14.2, 28}, {23.8, 5.2, 15}, -4, 32, 66, 0.4f},
    // The lamps at the edges of the tower, and those around its bell, each as if they were one lamp before it
    {ThingShape::kBellTower, {24, -7, 20.4}, {17, 10, 0}, -1, 24, 40, 0.5f, 0.2f, 0, 14},
    {ThingShape::kTowerBell, {8, -7, 90}, {12, 12, 10}, 0, 0, 0, 0, 0.2f},
};

double smooth(double from, double to, double at) {
    const double part = std::clamp((at - from) / (to - from), 0.0, 1.0);
    return part * part * (3 - 2 * part);
}

}  // namespace

const ScreenLight::Glass* ScreenLight::glass_of(ThingShape shape) {
    const auto found = std::find_if(std::begin(kGlasses), std::end(kGlasses), [&](const Glass& glass) { return glass.shape == shape; });
    return found == std::end(kGlasses) ? nullptr : found;
}

void ScreenLight::update(const std::vector<Stand>& stands, double time, float open) {
    constexpr float kOutshone = 0.4f;
    all_.clear();
    for (const Stand& stand : stands) {
        const Glass* const glass = stand.form && stand.screen >= 0 ? glass_of(stand.form->shape) : nullptr;
        if (!glass) continue;
        const double x = stand.left + stand.spot.aside + glass->middle.x, y = stand.spot.y + glass->front;
        all_.push_back({stand.instance, x, y, stand.spot.z, glass, ArcadeScenes::light(stand.screen, time) * (1 - kOutshone * open)});
    }
}

Colour ScreenLight::on(double x, double y) const {
    Colour all;
    for (const Screen& screen : all_) {
        const double down = y - screen.y, aside = std::fabs(x - screen.x), far = screen.glass->far;
        if (screen.glass->patch <= 0 || down < 0 || down > far || aside > screen.glass->wide) continue;
        const double much = (1 - smooth(0.45 * far, far, down)) * (1 - smooth(0.55 * screen.glass->wide, screen.glass->wide, aside));
        all = all + screen.colour * static_cast<float>(much);
    }
    return all;
}

void ScreenLight::draw(Graphics& graphics, const ShaderSet& shaders, const TiltedCamera& camera, double floor) const {
    // Under a machine there may be a thick carpet, so it is only near one of the floors.
    const auto lies_there = [&](const Screen& screen) { return screen.glass->patch > 0 && (screen.z > kLowerFloor / 2) == (floor > kLowerFloor / 2); };
    const auto count = std::count_if(all_.begin(), all_.end(), lies_there);
    if (count == 0) return;
    graphics.set_shader(shaders[ShaderSet::kScreenLight]);
    graphics.set_matrix(Graphics::kView, camera.ground(floor));
    graphics.set_matrix(Graphics::kProjection, camera.projection());
    graphics.set_matrix(Graphics::kWorld, {});
    // First it makes what lies there brighter, so that one still sees the pattern of the carpet and every shadow on it. Then some of its own colour
    // comes back even from dark wool.
    for (const bool is_first : {true, false}) {
        graphics.set_blend_factors(is_first ? 9 : 2, 2, 1, 2);
        beyond::put(graphics, "Much", is_first ? 0.25f : 0.13f);
        Vertex* corner = graphics.quads(static_cast<int>(count), graphics.plain().texture);
        for (const Screen& screen : all_) {
            if (!lies_there(screen)) continue;
            const auto part = [&](float value) { return static_cast<uint32_t>(std::lround(std::clamp(value * screen.glass->patch, 0.0f, 1.0f) * 255)); };
            const uint32_t colour = 0xff000000 | part(screen.colour.blue) << 16 | part(screen.colour.green) << 8 | part(screen.colour.red);
            const float left = static_cast<float>(screen.x - screen.glass->wide), right = static_cast<float>(screen.x + screen.glass->wide);
            const float top = static_cast<float>(screen.y), bottom = static_cast<float>(screen.y + screen.glass->far);
            *corner++ = {left, top, colour, -1, 0};
            *corner++ = {right, top, colour, 1, 0};
            *corner++ = {right, bottom, colour, 1, 1};
            *corner++ = {left, bottom, colour, -1, 1};
        }
    }
    graphics.set_shader(-1);
}

void ScreenLight::put(Graphics& graphics, const Stand& stand) const {
    const auto found = stand.screen < 0 ? all_.end() : std::find_if(all_.begin(), all_.end(), [&](const Screen& screen) { return screen.instance == stand.instance; });
    beyond::put(graphics, "ScreenHue", found == all_.end() ? Colour{} : found->colour * found->glass->own);
    if (found == all_.end()) return;
    const auto put_place = [&](const char* name, const Vector& at) {
        beyond::put(graphics, name, {static_cast<float>(at.x), static_cast<float>(at.y), static_cast<float>(at.z)});
    };
    const double over = found->glass->over;
    const Vector half{0, 0, found->glass->grows * static_cast<double>(stand.moved) / 2};
    put_place("ScreenAt", found->glass->middle + half);
    put_place("ScreenHalf", found->glass->half + half + Vector{over, over, over});
}

}  // namespace beyond
