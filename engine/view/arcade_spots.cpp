#include "view/arcade_spots.h"

#include <algorithm>
#include <cmath>

#include "view/camera.h"
#include "view/shader_tools.h"
#include "view/storey_arcade.h"

namespace beyond {

namespace {

constexpr double kTurn = 6.28318530717959;
constexpr float kMirror = 1.5f;                      // half as wide is a beam where it begins
constexpr Colour kPink{1.00f, 0.20f, 0.70f}, kTeal{0.12f, 0.82f, 0.96f};

double smooth(double from, double to, double at) {
    const double part = std::clamp((at - from) / (to - from), 0.0, 1.0);
    return part * part * (3 - 2 * part);
}
// Where something is while the walls around him lean back (leaning.h)
Vector leant(const TiltedCamera& camera, const Vector& at) {
    const Leaning::Point there = camera.leaning().at(at.x, at.y, at.z);
    return {there.x, there.y, there.z};
}
void put_way(Graphics& graphics, const char* name, const Vector& way) { put(graphics, name, {static_cast<float>(way.x), static_cast<float>(way.y), static_cast<float>(way.z)}); }

}  // namespace

const std::vector<ArcadeSpots::Box>& ArcadeSpots::boxes() {
    // Two in the north, on both sides of the tower with the bell, for the free floor before the machines there, and one over the door for whoever dances. No two of them keep the same time.
    static const std::vector<Box> kBoxes{
        {WallFrame::kNorth, 163.4, {214, 200, 0}, {60, 34, 0}, 1200, 0.10, kTeal},
        {WallFrame::kNorth, 306, {306, 188, 0}, {62, 40, 0}, 1080, 0.62, kPink},
        {WallFrame::kSouth, 256, {256, 406, 0}, {62, 9, 0}, 1320, 0.35, kTeal},
    };
    return kBoxes;
}

Vector ArcadeSpots::mirror_of(const Box& box, const UpperStorey::Run& run, bool is_around, double crown) {
    const double across = run.at + run.out() * (ArcadeGallery::wide(run, is_around) + ArcadeGallery::kMirror);
    return run.is_across() ? Vector{box.along, across, crown + ArcadeGallery::kBox} : Vector{across, box.along, crown + ArcadeGallery::kBox};
}

// A lying eight, so that it never stands still and never goes the same way back
Vector ArcadeSpots::lights_up(const Box& box, double time) {
    const double turn = kTurn * (time / box.period + box.begins);
    return {box.middle.x + box.swings.x * std::sin(turn), box.middle.y + box.swings.y * std::sin(2 * turn), 0};
}

void ArcadeSpots::update(const UpperStorey* hall, double x, double y, double time, float open) {
    constexpr double kWide = 15, kLongest = 1.7;
    all_.clear(), mouths_.clear();
    x_ = x, y_ = y;
    if (!hall) return;
    const Vector corner{x, y, 0};
    const bool is_around = std::any_of(hall->runs.begin(), hall->runs.end(), [](const UpperStorey::Run& run) { return run.side == WallFrame::kSouth; });  // Hall::closes
    for (const Box& box : boxes()) {
        const auto run = std::find_if(hall->runs.begin(), hall->runs.end(), [&](const UpperStorey::Run& each) { return each.side == box.side; });
        if (run == hall->runs.end()) continue;
        UpperStorey::Run own = *run;
        own.at -= run->is_across() ? y : x;
        const Vector from = mirror_of(box, own, is_around, hall->crown), to = lights_up(box, time), way = to - from;
        // It falls on the floor aslant, and so what it lights up there is longer than wide.
        const double high = from.z / std::max(length(way), 1.0);
        all_.push_back({from + corner, to + corner, box.colour * (1 - 0.6f * open), kWide, kWide * std::min(1 / std::max(high, 0.1), kLongest)});
    }
    for (const UpperStorey::Run& run : hall->runs) {
        if (!is_around || run.is_across() || run.hangs_out <= 0) continue;
        const Vector way{run.out() * ArcadeGallery::kBlows.y, 0, ArcadeGallery::kBlows.z};
        for (const double along : ArcadeGallery::kMouths) mouths_.push_back({Vector{run.at + run.out() * ArcadeGallery::kDuctOut, y + along, hall->crown + ArcadeGallery::kDuct} + way * ArcadeGallery::kMouth, way});
    }
}

Colour ArcadeSpots::on(double x, double y) const {
    Colour all;
    for (const Beam& beam : all_) {
        const double far = std::hypot(x - beam.to.x, y - beam.to.y);
        all = all + beam.colour * static_cast<float>(0.5 * (1 - smooth(0.4 * beam.wide, 1.5 * beam.wide, far)));
    }
    return all;
}

void ArcadeSpots::draw_on_floor(Graphics& graphics, const ShaderSet& shaders, const TiltedCamera& camera) const {
    if (all_.empty() || !shaders.has(ShaderSet::kSpot)) return;
    graphics.set_shader(shaders[ShaderSet::kSpot]);
    graphics.set_matrix(Graphics::kView, camera.ground());
    graphics.set_matrix(Graphics::kProjection, camera.projection());
    graphics.set_matrix(Graphics::kWorld, {});
    put(graphics, "Lies", 1.0f);
    // As the light of the screens does it (ScreenLight::draw): first the carpet gets brighter with its pattern and every shadow on it, and then some of the light's own colour comes back from dark wool.
    for (const bool is_first : {true, false}) {
        graphics.set_blend_factors(is_first ? 9 : 2, 2, 1, 2);
        for (const Beam& beam : all_) {
            const Vector along = unit(Vector{beam.to.x - beam.from.x, beam.to.y - beam.from.y, 0});
            put_way(graphics, "From", beam.to - along * beam.deep);
            put_way(graphics, "Along", along * (2 * beam.deep));
            put_way(graphics, "Aside", {-along.y, along.x, 0});
            put(graphics, "Wide", {static_cast<float>(beam.wide), static_cast<float>(beam.wide)});
            put(graphics, "Tint", beam.colour * (is_first ? 0.42f : 0.10f));
            put_picture(graphics, graphics.plain().texture, {-1, 0, 1, 1});
        }
    }
    graphics.set_shader(-1);
}

void ArcadeSpots::draw_in_air(Graphics& graphics, const ShaderSet& shaders, const TiltedCamera& camera, float time) const {
    if (all_.empty() || !shaders.have_all() || !shaders.has(ShaderSet::kSpot)) return;
    const TiltedCamera::Way at = camera.eye();
    const Vector eye{static_cast<double>(at.x), static_cast<double>(at.y), static_cast<double>(at.z)};
    const double now = static_cast<double>(time);
    graphics.set_shader(shaders[ShaderSet::kSpot]);
    graphics.set_matrix(Graphics::kView, camera.ground());
    graphics.set_matrix(Graphics::kProjection, camera.projection());
    graphics.set_matrix(Graphics::kWorld, {});
    graphics.set_blend_factors(2, 4, 1, 2);
    put(graphics, "Lies", 0.0f);
    put(graphics, "EyeAt", {at.x, at.y, at.z});
    put_way(graphics, "Hall", {x_, y_, 0});
    put(graphics, "Drifts", {static_cast<float>(std::fmod(now * 0.011, kTurn)), static_cast<float>(std::fmod(now * 0.016, kTurn))});
    // From above one only sees where it begins: nothing lies over the floor there. An eye in the hall has it until it is lost over the heads.
    const bool goes_down = camera.is_around();
    put(graphics, "Ends", {goes_down ? 0.30f : 0.04f, goes_down ? 1.0f : 0.36f});
    for (const Beam& beam : all_) {
        const Vector from = leant(camera, beam.from), way = beam.to - from, half = from + way * 0.5, to_eye = eye - half, aside = cross(unit(way), unit(to_eye));
        // Haze throws most of a light on, and less of it back or aside: a beam that comes towards an eye is brighter. One that comes right into it has no side.
        const double turned = length(aside), towards = std::max(dot(unit(way), unit(to_eye)), 0.0), strong = smooth(0.10, 0.35, turned) * (0.62 + 0.55 * towards * towards);
        if (strong <= 0) continue;
        put_way(graphics, "From", from);
        put_way(graphics, "Along", way);
        put_way(graphics, "Aside", unit(aside));
        put(graphics, "Wide", {kMirror, static_cast<float>(beam.wide)});
        put(graphics, "Tint", beam.colour * static_cast<float>(0.66 * strong));
        put_picture(graphics, graphics.plain().texture, {-1, 0, 1, 1});
    }
    if (camera.is_around()) draw_ribbons(graphics, camera, now);
    graphics.set_shader(-1);
}

// Three at each mouth, on one card that turns around the way of the air to the eye
void ArcadeSpots::draw_ribbons(Graphics& graphics, const TiltedCamera& camera, double time) const {
    constexpr double kLong = 16, kHalf = 9;
    const TiltedCamera::Way at = camera.eye();
    const Vector eye{static_cast<double>(at.x), static_cast<double>(at.y), static_cast<double>(at.z)};
    graphics.set_blend_factors(2, 6, 1, 2);
    put(graphics, "Lies", 2.0f);
    put(graphics, "Wide", {static_cast<float>(kHalf), static_cast<float>(kHalf)});
    put(graphics, "Tint", Colour{0.62f, 0.60f, 0.66f});
    for (size_t i = 0; i < mouths_.size(); i++) {
        const Vector from = leant(camera, mouths_[i].at), way = leant(camera, mouths_[i].at + mouths_[i].way * kLong) - from, aside = cross(unit(way), unit(eye - from));
        if (length(aside) < 0.05) continue;
        const Vector down = unit(aside) * (aside.z > 0 ? -1.0 : 1.0);
        const double begins = 1.7 * static_cast<double>(i);  // No two of them flutter alike.
        put_way(graphics, "From", from);
        put_way(graphics, "Along", way);
        put_way(graphics, "Aside", down);
        put(graphics, "Drifts", {static_cast<float>(std::fmod(time * 0.19 + begins, kTurn)), static_cast<float>(std::fmod(time * 0.083 + 2 * begins, kTurn))});
        put(graphics, "Ends", {static_cast<float>(-6 * down.z), 0.0f});
        put_picture(graphics, graphics.plain().texture, {-1, 0, 1, 1});
    }
}

}  // namespace beyond
