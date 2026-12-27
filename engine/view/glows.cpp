#include "view/glows.h"

#include <algorithm>
#include <cmath>

#include "view/shader_tools.h"

namespace beyond {

namespace {
bool lies(const Glow& glow) { return glow.shape < Glow::kShaft; }
bool belongs(const Glow& glow, const Stand& stand, Glows::Side side) {
    return glow.on && glow.on == stand.instance && glow.behind == (side == Glows::kBehind);
}
}  // namespace

void Glows::draw(const Frame& frame, Where where) {
    for (const Glow& glow : frame.stage.glows) {
        const Place& at = glow.at;
        const Where place = !lies(glow) ? kInAir : at.z < kLowerFloor / 2 ? kOnLowerFloor : kOnUpperFloor;
        if (!glow.on && place == where) draw(frame, glow, lies(glow) ? frame.camera.ground(at.z) : frame.camera.standing({at.y, at.z, at.y, at.y}));
    }
}

void Glows::draw_at(const Frame& frame, const Stand& stand, Side side) {
    for (const Glow& glow : frame.stage.glows) {
        const Place& at = glow.at;
        if (!belongs(glow, stand, side)) continue;
        draw(frame, glow, frame.camera.standing(stand.form ? Spot{at.y, at.z, at.y, at.y} : stand.spot));
    }
}

bool Glows::has(const Frame& frame, const Stand& stand, Side side) {
    const std::vector<Glow>& glows = frame.stage.glows;
    return std::any_of(glows.begin(), glows.end(), [&](const Glow& glow) { return belongs(glow, stand, side); });
}

void Glows::draw(const Frame& frame, const Glow& glow, const Matrix& view) {
    Place at = glow.at;
    at.y -= glow.over;
    const bool is_carpet = glow.shape == Glow::kCarpet, shows_floor = is_carpet || glow.shape == Glow::kHole, takes = glow.shape == Glow::kMouth;
    graphics_.set_shader(shaders_[ShaderSet::kGlow]);
    graphics_.set_matrix(Graphics::kView, view);
    graphics_.set_matrix(Graphics::kProjection, frame.camera.projection());
    graphics_.set_matrix(Graphics::kWorld, {});
    // Light on a floor makes that brighter, and shows what lies there. A canvas can only double it at a time.
    graphics_.set_blend_factors(takes ? 1 : shows_floor ? 9 : 2, shows_floor ? 2 : 4, 1, 2);
    const int times = shows_floor ? std::max(static_cast<int>(std::ceil(std::max({glow.colour.red, glow.colour.green, glow.colour.blue}))), 1) : 1;
    const bool is_column = glow.shape == Glow::kShaft || glow.shape == Glow::kRise;
    put(graphics_, "Kind", {static_cast<float>(glow.shape), frame.time, glow.high, is_column ? glow.wide / glow.high : glow.aside ? 1.0f : 0.0f});
    put(graphics_, "Shine", glow.colour * (1 / static_cast<float>(times)));
    const bool is_round = !is_column && !is_carpet && glow.shape != Glow::kInside && !takes;
    const float left = at.x - glow.wide, right = at.x + glow.wide;
    if (is_carpet) put_shadows(frame, glow);
    const int texture = graphics_.plain().texture;
    const Rectangle whole{left, at.y - (is_round ? glow.wide : glow.high), right, at.y + (is_round ? glow.wide : 0)};
    for (int i = 0; i < times; i++) {
        if (is_carpet) lay_carpet(glow);
        else put_picture(graphics_, texture, whole);
    }
    if (shaders_.are_bright() && !lies(glow) && !takes) {
        // With HDR its middle can be above 1. That much of it would take away light that is as bright behind it, so it is only added.
        graphics_.set_blend_factors(2, 2, 1, 2);
        put(graphics_, "Above", 1.0f);
        put_picture(graphics_, texture, whole);
        put(graphics_, "Above", 0.0f);
    }
    graphics_.set_shader(-1);
}

// Its picture begins at the opening, whichever way that leads.
void Glows::lay_carpet(const Glow& glow) {
    constexpr float kCorners[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
    Vertex* const corner = graphics_.quads(1, graphics_.plain().texture);
    for (int i = 0; i < 4; i++) {
        const float across = (kCorners[i][0] * 2 - 1) * glow.wide, away = kCorners[i][1] * glow.high;
        corner[i] = {glow.at.x + (glow.aside ? away : across), glow.at.y + (glow.aside ? across : away), 0xffffffff, kCorners[i][0], kCorners[i][1]};
    }
}

// The shadows of the lamp that is the same light.
void Glows::put_shadows(const Frame& frame, const Glow& glow) {
    float channels[2] = {}, own[4] = {}, second = 0;
    const bool knows_all = shaders_.have_all() && !frame.lighting.rain();
    const auto light = std::find_if(frame.stage.lights.begin(), frame.stage.lights.end(), [&](const Stage::Light& one) { return one.name == glow.light; });
    for (int i = 0; shadows_ && light != frame.stage.lights.end() && i < (knows_all ? Lamps::kMost : Lamps::kShadows); i++) {
        const Lamps::Place& lamp = frame.lighting.lamps().rests(i);
        if (lamp.x != light->lamp.x || lamp.y != light->lamp.y) continue;
        if (knows_all) {
            own[i % 4] = 1;
            second = i / 4 ? 1 : 0;
            break;
        }
        // Another lamp may have its shadows in the same colour (shadows.h). Then nobody knows whose they are.
        const Lamps& lamps = frame.lighting.lamps();
        channels[i % 2] = lamps.shadow(i) * (1 - lamps.shadow((i + 2) % Lamps::kShadows));
    }
    const bool upper = glow.at.z > kLowerFloor / 2;
    const FloorPair::Mapping on = shadows_ ? shadows_->mapping(frame.atlas, upper) : FloorPair::mapping(frame.atlas, upper);
    const float across = on.numbers[2], down = on.numbers[3], wide = 2 * glow.wide;
    const float left = glow.at.x - (glow.aside ? 0 : glow.wide), top = glow.at.y - (glow.aside ? glow.wide : 0);
    put(graphics_, "Cast", channels);
    put(graphics_, "CastBy", own);
    put(graphics_, "Second", second);
    put(graphics_, "OnFloor", {on.numbers[0] + left * across, on.numbers[1] + top * down, (glow.aside ? glow.high : wide) * across,
                               (glow.aside ? wide : glow.high) * down});
    if (shadows_) put_texture(graphics_, "Shadow", shadows_->canvas(), Graphics::kFiltered);
}

}  // namespace beyond
