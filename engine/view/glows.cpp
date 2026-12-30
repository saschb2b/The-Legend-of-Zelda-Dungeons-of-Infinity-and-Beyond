#include "view/glows.h"

#include <algorithm>
#include <cmath>

#include "view/figures.h"
#include "view/shader_tools.h"

namespace beyond {

namespace {
bool lies(const Glow& glow) { return glow.shape < Glow::kShaft; }
// An eye that goes around may come into the light of a lamp, which would lie over all of its picture then. From 0 to 1: how much of it is left.
float seen_from(const TiltedCamera& camera, const Glow& glow) {
    constexpr float kInside = 0.5f, kOutside = 1.5f;
    if (!camera.is_around() || lies(glow)) return 1;
    const TiltedCamera::Way eye = camera.eye();
    const float far = std::hypot(static_cast<float>(eye.x) - glow.at.x, static_cast<float>(eye.y) - glow.at.y, static_cast<float>(eye.z) - glow.at.z);
    const float part = std::clamp((far / std::max(glow.wide, 1.0f) - kInside) / (kOutside - kInside), 0.0f, 1.0f);
    return part * part * (3 - 2 * part);
}
bool is_covered(const Glow& glow, const Stand& stand) { return glow.chest && glow.chest == stand.instance; }
Spot spot_of(const Glow& glow) { return {glow.at.y, glow.at.z, glow.at.y, glow.at.y}; }
double floor_at(double z) { return z < kLowerFloor / 2 ? kLowerFloor : 0; }
const Stand* stand_of(const Frame& frame, int number) {
    const auto found = std::find_if(frame.stands.begin(), frame.stands.end(), [&](const Stand& one) { return number && one.instance == number; });
    return found == frame.stands.end() ? nullptr : &*found;
}
bool belongs(const Glow& glow, const Stand& stand, Glows::Side side) {
    return (side == Glows::kBehind && is_covered(glow, stand)) || (glow.on && glow.on == stand.instance && glow.behind == (side == Glows::kBehind));
}
}  // namespace

void Glows::draw(const Frame& frame, Where where) {
    for (const Glow& glow : frame.stage.glows) {
        const Place& at = glow.at;
        const Where place = !lies(glow) ? kInAir : at.z < kLowerFloor / 2 ? kOnLowerFloor : kOnUpperFloor;
        if (glow.spared && shaders_.quality() == Quality::kSmallest) continue;
        const Spot spot = spot_of(glow);
        if (!glow.on && place == where) draw(frame, glow, lies(glow) ? frame.camera.ground(at.z) : frame.camera.standing(spot, at.x), glow.chest ? over_chest() : 1, floor_under(frame.camera, glow, spot, floor_at(at.z)));
    }
}

// So much of the light of what comes out of a chest lies over that. More of it, and nobody would see the wood of the lid, nor its lock. Only the best quality draws it twice.
float Glows::over_chest() const { return shaders_.have_all() ? 0.35f : 0; }

void Glows::draw_at(const Frame& frame, const Stand& stand, Side side, float left) {
    constexpr float kOverRim = 2;
    const Stand* const find = stand_of(frame, stand.find);
    for (Glow glow : frame.stage.glows) {
        if (!belongs(glow, stand, side)) continue;
        const bool covered = is_covered(glow, stand);
        const Stand* const chest = stand_of(frame, glow.chest);
        const Stand& whose = covered && find ? *find : stand;
        // What is still in a chest shines out of its opening, not through its front.
        if (whose.rises >= 0) glow.over = std::max(glow.over, glow.at.y - static_cast<float>(whose.ends) + kOverRim);
        const float part = covered ? 1 - over_chest() : glow.chest ? over_chest() : 1;
        draw(frame, glow, place_of(frame.camera, glow, whose, find, side), left * part,
             floor_under(frame.camera, glow, whose.form ? spot_of(glow) : whose.spot, chest ? chest->spot.z : floor_at(whose.spot.z)));
    }
}

Matrix Glows::place_of(const TiltedCamera& camera, const Glow& glow, const Stand& stand, const Stand* find, Side side) {
    constexpr double kApart = 0.15;
    const Place& at = glow.at;
    if (!stand.form) return camera.standing(stand.spot, stand.middle, Figures::before_of(stand) + (side == kOver ? kApart : -kApart));
    if (!camera.is_around() || !find) return camera.standing(spot_of(glow), at.x);
    // The light in a chest is behind what lies in there. For such an eye two planes whose feet are not at the same height are not quite parallel, so both have the same one.
    const double row = camera.upright() / std::max(camera.sine(), 0.3);  // so high is one of a picture (figure_shaders.h)
    return camera.standing({find->spot.y, find->spot.z, at.y + (at.z - find->spot.z) / row, at.y}, at.x, Figures::before_of(*find) - 2 * kApart);
}

float Glows::floor_under(const TiltedCamera& camera, const Glow& glow, const Spot& spot, double floor) {
    if (glow.shape != Glow::kRays || !camera.is_around()) return kNoFloor;
    const double x = glow.at.x, middle = glow.at.y - glow.over;
    const TiltedCamera::Point foot = camera.project(x, spot.y, spot.z), there = camera.project(x, spot.y, floor);
    return static_cast<float>(spot.foot + (there.y - foot.y) / foot.size - middle) / glow.wide;
}

bool Glows::has(const Frame& frame, const Stand& stand, Side side) {
    const std::vector<Glow>& glows = frame.stage.glows;
    return std::any_of(glows.begin(), glows.end(), [&](const Glow& glow) { return belongs(glow, stand, side); });
}

void Glows::draw(const Frame& frame, const Glow& glow, const Matrix& view, float left_there, float under) {
    const float seen = seen_from(frame.camera, glow) * left_there;
    if (seen <= 0) return;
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
    put(graphics_, "Kind", {static_cast<float>(glow.shape), frame.time, is_carpet ? glow.begins : glow.shape == Glow::kRise ? glow.soft : glow.high,
                           is_column ? glow.wide / glow.high : glow.shape == Glow::kRays ? under : glow.aside ? 1.0f : 0.0f});
    put(graphics_, "Shine", glow.colour * (seen / static_cast<float>(times)));
    const bool is_round = !is_column && !is_carpet && glow.shape != Glow::kInside && !takes;
    const float left = at.x - glow.wide, right = at.x + glow.wide;
    if (is_carpet) put_shadows(frame, glow);
    const int texture = graphics_.plain().texture;
    const Rectangle whole{left, at.y - (is_round ? glow.wide : glow.high), right, at.y + (is_round ? glow.wide : 0)};
    for (int i = 0; i < times; i++) {
        if (is_carpet) lay_carpet(glow);
        else put_picture(graphics_, texture, whole);
    }
    if (is_carpet && glow.soft > 0) {
        // Over the dark sill the floor has little colour to multiply. Screen a little of the same light there, leaving bright stone alone.
        graphics_.set_blend_factors(2, 4, 1, 2);
        put(graphics_, "Shine", glow.colour * (seen * glow.soft));
        lay_carpet(glow);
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
