#include "view/glows.h"

#include <algorithm>
#include <cmath>

#include "view/shader_tools.h"

namespace beyond {

namespace {
bool lies(const Glow& glow) { return glow.shape < Glow::kShaft; }
}  // namespace

void Glows::draw(const Frame& frame, Where where) {
    for (const Glow& glow : frame.stage.glows) {
        const Place& at = glow.at;
        const Where place = !lies(glow) ? kInAir : at.z < kLowerFloor / 2 ? kOnLowerFloor : kOnUpperFloor;
        if (glow.on < 0 && place == where) draw(frame, glow, lies(glow) ? frame.camera.ground(at.z) : frame.camera.standing({at.y, at.z, at.y, at.y}));
    }
}

void Glows::draw_over(const Frame& frame, const Stand& stand) {
    constexpr double kNear = 48;  // there may be more than one of its kind
    for (const Glow& glow : frame.stage.glows) {
        if (glow.on < 0 || glow.on != stand.object || std::hypot(glow.at.x - stand.x, glow.at.y - stand.y) > kNear) continue;
        draw(frame, glow, frame.camera.standing(stand.spot));
    }
}

void Glows::draw(const Frame& frame, const Glow& glow, const Matrix& view) {
    const Place& at = glow.at;
    const bool is_carpet = glow.shape == Glow::kCarpet;
    graphics_.set_shader(shaders_[ShaderSet::kGlow]);
    graphics_.set_matrix(Graphics::kView, view);
    graphics_.set_matrix(Graphics::kProjection, frame.camera.projection());
    graphics_.set_matrix(Graphics::kWorld, {});
    // Light on a floor makes that brighter, and shows what lies there. A canvas can only double it at a time.
    graphics_.set_blend_factors(is_carpet ? 9 : 2, is_carpet ? 2 : 4, 1, 2);
    const int times = is_carpet ? std::max(static_cast<int>(std::ceil(std::max({glow.colour.red, glow.colour.green, glow.colour.blue}))), 1) : 1;
    put(graphics_, "Kind", {static_cast<float>(glow.shape), frame.time, glow.high, 0});
    put(graphics_, "Shine", glow.colour * (1 / static_cast<float>(times)));
    const bool is_round = glow.shape == Glow::kPool || glow.shape == Glow::kRing || glow.shape == Glow::kRays || glow.shape == Glow::kSpark;
    const float left = at.x - glow.wide, right = at.x + glow.wide;
    if (is_carpet) put_shadows(frame, glow, {left, at.y, right, at.y + glow.high});
    const int texture = graphics_.plain().texture;
    for (int i = 0; i < times; i++) {
        if (is_round) put_picture(graphics_, texture, {left, at.y - glow.wide, right, at.y + glow.wide});
        else if (!is_carpet) put_picture(graphics_, texture, {left, at.y - glow.high, right, at.y});
        else if (glow.high > 0) put_picture(graphics_, texture, {left, at.y, right, at.y + glow.high});
        else put_part(graphics_, texture, {left, at.y + glow.high, right, at.y}, {0, 1, 1, 0});
    }
    graphics_.set_shader(-1);
}

// The shadows of the lamp that is the same light. `around` is where the glow lies, from its foot on.
void Glows::put_shadows(const Frame& frame, const Glow& glow, const Rectangle& around) {
    float channels[2] = {};
    const auto light = std::find_if(frame.stage.lights.begin(), frame.stage.lights.end(), [&](const Stage::Light& one) { return one.name == glow.light; });
    for (int i = 0; shadows_ && light != frame.stage.lights.end() && i < Lamps::kShadows; i++) {
        const Lamp& lamp = frame.lighting.lamps().at(i);
        // Another lamp may have its shadows in the same colour (shadows.h). Then nobody knows whose they are.
        const Lamps& lamps = frame.lighting.lamps();
        if (lamp.x == light->lamp.x && lamp.y == light->lamp.y) channels[i % 2] = lamps.shadow(i) * (1 - lamps.shadow((i + 2) % Lamps::kShadows));
    }
    const FloorPair::Mapping on = FloorPair::mapping(frame.atlas, glow.at.z > kLowerFloor / 2);
    const float across = on.numbers[2], down = on.numbers[3];
    put(graphics_, "Cast", channels);
    put(graphics_, "OnFloor", {on.numbers[0] + around.left * across, on.numbers[1] + around.top * down, (around.right - around.left) * across,
                               (around.bottom - around.top) * down});
    if (shadows_) put_texture(graphics_, "Shadow", shadows_, Graphics::kFiltered);
}

}  // namespace beyond
