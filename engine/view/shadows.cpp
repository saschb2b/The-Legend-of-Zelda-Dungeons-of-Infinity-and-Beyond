#include "view/shadows.h"

#include <algorithm>
#include <cmath>

#include "view/shader_tools.h"

namespace beyond {

namespace {
constexpr int kDensity = 1;  // pixels in a row for each one of the game

// Where the shadow of the main light falls from something one pixel high.
constexpr float kFallX = 0.55f, kFallY = 0.4f;

bool throws_shadow(const Stand& stand, bool upper) {
    return stand.casts > 0 && stand.level == (upper ? kLevelUpper : kLevelLower);
}

uint32_t channel_of(int channel, float strength) {
    return static_cast<uint32_t>(std::lround(std::clamp(strength, 0.0f, 1.0f) * 255)) << (8 * channel);
}
}  // namespace

void Shadows::open(Quality quality) {
    quality_ = quality;
    canvas_ = graphics_.add_surface(2 * Atlas::kWidth * kDensity, Atlas::kHeight * kDensity);
}

void Shadows::close() {
    if (canvas_) graphics_.remove_texture(canvas_);
    canvas_ = 0;
}

Atlas::Mapping Shadows::mapping(const Atlas& atlas, bool upper) const {
    constexpr float kAcross = 0.5f / Atlas::kWidth, kDown = 1.0f / Atlas::kHeight;
    return {{(upper ? 0.5f : 0) - atlas.x * kAcross, -atlas.y * kDown, kAcross, kDown}};
}

void Shadows::draw(const Atlas& atlas, int flat, const std::vector<Stand>& stands, const Lighting& lighting, const SceneryLook& look) {
    graphics_.set_target(canvas_);
    graphics_.clear(0);
    graphics_.set_filter(true);
    graphics_.set_blend_factors(2, 4, 2, 6);  // shadows over each other are not darker than one
    // The main light does not reach dark rooms. There one lamp takes its place in the lesser quality.
    const int lamps = quality_ == Quality::kFull ? Lamps::kShadows : quality_ == Quality::kLight && lighting.open() < 1 ? 1 : 0;
    for (const bool upper : {false, true}) {
        const int left = upper ? Atlas::kWidth * kDensity : 0;
        graphics_.set_view(atlas.x, atlas.y, Atlas::kWidth, Atlas::kHeight, {left, 0, Atlas::kWidth * kDensity, Atlas::kHeight * kDensity});
        if (lighting.open() > 0) {
            draw_main(stands, upper);
            draw_scenery(atlas, flat, upper, {kFallX, kFallY, 0, 0}, {0, 0, 0, 1}, look);
        }
        for (int i = 0; i < lamps; i++) {
            const Lamp& lamp = lighting.lamps().at(i);
            const float strength = lighting.lamps().shadow(i);
            if (strength <= 0) continue;
            draw_lamp(stands, upper, lamp, i, strength);
            if (lamp.on_scenery) continue;
            const float height = std::max(lamp.z - (upper ? 0 : kLowerFloor), 8.0f), most = 0.85f * strength;
            draw_scenery(atlas, flat, upper, {lamp.x, lamp.y, height, 1 / (lamp.reach * lamp.reach)},
                         {i == 0 ? most : 0, i == 1 ? most : 0, i == 2 ? most : 0, 0}, look);
        }
    }
    graphics_.set_shader(-1);
    graphics_.set_filter(false);
    graphics_.reset_target();
}

// Pictures of things lie on the floor, slanted.
void Shadows::draw_main(const std::vector<Stand>& stands, bool upper) {
    graphics_.set_shader(shaders_[ShaderSet::kShape]);
    for (const Stand& stand : stands) {
        if (!throws_shadow(stand, upper)) continue;
        const float end = static_cast<float>(stand.spot.foot + stand.below);
        const Matrix lean{{1, 0, 0, 0, -kFallX, -kFallY, 0, 0, 0, 0, 1, 0, end * kFallX, end * (1 + kFallY), 0, 1}};
        graphics_.draw_shapes(stand.drawing, lean, channel_of(3, stand.casts));
    }
}

// The same away from a lamp. The picture is turned towards it first, so that its shadow is never only a line.
void Shadows::draw_lamp(const std::vector<Stand>& stands, bool upper, const Lamp& lamp, int channel, float strength) {
    graphics_.set_shader(shaders_[ShaderSet::kShape]);
    for (const Stand& stand : stands) {
        if (!throws_shadow(stand, upper)) continue;
        const float middle = static_cast<float>(stand.middle), end = static_cast<float>(stand.spot.foot + stand.below), z = static_cast<float>(stand.spot.z);
        const Lamp::Arrival light = lamp.arrive(middle, end, z);
        const float far = std::hypot(light.across, light.down);
        if (light.part < 0.02f || far < 8) continue;
        const float x = -light.across / far, y = -light.down / far, length = std::clamp(far / std::max(lamp.z - z, 8.0f) * 0.55f, 0.3f, 1.5f);
        const float turn = y > 0 ? -1.0f : 1.0f, across = -y * turn, down = x * turn;  // never the wrong way around
        const float fall_x = x * length, fall_y = y * length;
        const Matrix lean{{across, down, 0, 0, -fall_x, -fall_y, 0, 0, 0, 0, 1, 0, middle - across * middle + end * fall_x, end - down * middle + end * fall_y, 0, 1}};
        const float near = std::clamp((far - 8) / 6, 0.0f, 1.0f);
        graphics_.draw_shapes(stand.drawing, lean, channel_of(channel, std::min(light.part * 1.6f, 0.85f) * near * strength * stand.casts));
    }
}

void Shadows::draw_scenery(const Atlas& atlas, int flat, bool upper, const float (&from)[4], const float (&strength)[4], const SceneryLook& look) {
    // Scenery that reaches over the upper floor still throws its shadow on the lower one.
    const Props::Group first = upper ? Props::kOnUpper : Props::kOnLower, last = upper ? Props::kOnUpper : Props::kReachingUp;
    const double top = atlas.y - 32, bottom = atlas.y + Atlas::kHeight + 32;
    for (int group = first; group <= last; group++) {
        if (!rooms_.has_props(static_cast<Props::Group>(group), top, bottom)) continue;
        graphics_.set_shader(shaders_[ShaderSet::kSceneryShadow]);
        look.use(graphics_, atlas);
        put(graphics_, "From", from);
        put(graphics_, "Floor", upper ? 0 : kLowerFloor);
        put(graphics_, "Strength", strength);
        rooms_.draw_props(static_cast<Props::Group>(group), top, bottom, flat);
    }
}

}  // namespace beyond
