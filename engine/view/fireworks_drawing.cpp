#include "view/fireworks_drawing.h"

#include <algorithm>
#include <cmath>

#include "view/cover.h"
#include "view/look.h"
#include "view/rooms.h"
#include "view/stage.h"

namespace beyond {

namespace {

constexpr Colour kWhite{1, 1, 1}, kEmber{1.0f, 0.66f, 0.30f};

uint32_t packed(const Colour& colour, float strength) {
    const auto part = [](float value) { return static_cast<uint32_t>(std::lround(std::clamp(value, 0.0f, 1.0f) * 255)); };
    return part(colour.red) | part(colour.green) << 8 | part(colour.blue) << 16 | part(strength) << 24;
}

// Of the rain's shader (rain_shaders.h): what it draws, and where in the texture it has full light all along a stroke.
constexpr float kLine = 0, kDot = 2, kFrom = 0.66f, kTo = 0.88f;

}  // namespace

void FireworksDrawing::begin(bool lies_over) {
    plain_ = graphics_.plain();
    graphics_.set_shader(shaders_[ShaderSet::kRain]);
    if (lies_over) graphics_.set_blend_factors(2, 6, 2, 6);
    else graphics_.set_blend_factors(2, 2, 1, 2);
}

void FireworksDrawing::end() { graphics_.set_shader(-1); }

FireworksDrawing::Point FireworksDrawing::point_of(const Fireworks::Place& place) {
    if (view_.camera) return point_from_above(place);
    return {view_.x + place.x * view_.radius, view_.y + place.z * view_.radius * view_.up};
}

// A sign lies as the picture does, or nobody could read it.
FireworksDrawing::Point FireworksDrawing::point_from_above(const Fireworks::Place& place) {
    constexpr float kNear = 22, kFar = 62, kFaint = 0.25f;
    const TiltedCamera& camera = *view_.camera;
    const float up = -view_.up * view_.radius * place.z, cosine = static_cast<float>(camera.cosine()), sine = static_cast<float>(camera.sine());
    const float x = view_.x + view_.radius * place.x, y = view_.y + view_.radius * place.y - (is_flat_ ? up * cosine : 0), z = view_.z + up * (is_flat_ ? sine : 1);
    const TiltedCamera::Point at = camera.project(static_cast<double>(x), static_cast<double>(y), static_cast<double>(z));
    Point point{static_cast<float>(at.x), static_cast<float>(at.y), static_cast<float>(at.size), 1};
    point.shown = kFaint + (1 - kFaint) * softly(part_of(std::hypot(point.x - view_.clear_x, point.y - view_.clear_y), kNear, kFar));
    if (view_.water) {
        // Where the way to it goes through the surface
        const TiltedCamera::Way eye = camera.eye();
        const float part = (eye.z - view_.ground) / (eye.z - z);
        if (!is_water(eye.x + (x - eye.x) * part, eye.y + (y - eye.y) * part)) point.shown = 0;
    }
    return point;
}

bool FireworksDrawing::is_water(float x, float y) {
    constexpr float kHalf = 0.5f * kPart * kAcross;
    auto known = std::find_if(known_.begin(), known_.end(), [&](const Known& one) { return one.number == number_; });
    if (known == known_.end()) known = known_.insert(known_.end(), {number_, x - kHalf, y - kHalf, {}});
    const int column = static_cast<int>(std::floor((x - known->left) / kPart)), row = static_cast<int>(std::floor((y - known->top) / kPart));
    if (column < 0 || row < 0 || column >= kAcross || row >= kAcross) return false;
    int8_t& part = known->parts[static_cast<size_t>(row * kAcross + column)];
    if (part == 0) {
        const double middle_x = static_cast<double>(known->left) + (column + 0.5) * kPart, middle_y = static_cast<double>(known->top) + (row + 0.5) * kPart;
        part = view_.water->has_liquid(middle_x, middle_y) && cover_at(*view_.water, middle_x, middle_y, view_.camera->eye()).on == Cover::kWater ? 1 : -1;
    }
    return part > 0;
}

void FireworksDrawing::add_dot(const Point& at, float radius, const Colour& colour, float strength) {
    radius *= at.size;
    strength *= at.shown;
    if (strength < 0.004f) return;
    const uint32_t light = packed(colour, strength);
    Vertex* const corner = graphics_.quads(1, plain_.texture);
    corner[0] = {at.x - radius, at.y - radius, light, kDot, 0};
    corner[1] = {at.x + radius, at.y - radius, light, kDot + 1, 0};
    corner[2] = {at.x + radius, at.y + radius, light, kDot + 1, 1};
    corner[3] = {at.x - radius, at.y + radius, light, kDot, 1};
}

// With four thin points, as what glints has it everywhere in the game.
void FireworksDrawing::add_star(const Point& at, float radius, const Colour& colour, float strength) {
    const float thin = std::max(radius * 0.16f, 0.6f * view_.pixel);
    const auto end_at = [&](float across, float down) { return Point{at.x + across * radius * at.size, at.y + down * radius * at.size, at.size, at.shown}; };
    const Point left = end_at(-1, 0), right = end_at(1, 0), top = end_at(0, -1), bottom = end_at(0, 1);
    for (const Point& end : {left, right, top, bottom}) add_line({end, thin, 0}, {at, thin, strength}, colour);
}

// What would be thinner than a pixel of the canvas gets as wide as that and fainter.
void FireworksDrawing::add_line(const End& from, const End& to, const Colour& colour) {
    const float across = to.at.x - from.at.x, down = to.at.y - from.at.y, length = std::hypot(across, down);
    if (length < 0.05f * view_.pixel || std::max(from.strength * from.at.shown, to.strength * to.at.shown) < 0.004f) return;
    Vertex* const corner = graphics_.quads(1, plain_.texture);
    const auto put_end = [&](int first, int second, const End& end, float along) {
        const float own = end.wide * end.at.size, wide = std::max(own, view_.pixel), side_x = -down / length * wide, side_y = across / length * wide;
        const uint32_t light = packed(colour, end.strength * end.at.shown * own / wide);
        corner[first] = {end.at.x - side_x, end.at.y - side_y, light, kLine, along};
        corner[second] = {end.at.x + side_x, end.at.y + side_y, light, kLine + 1, along};
    };
    put_end(0, 1, from, kFrom);
    put_end(3, 2, to, kTo);
}

// A thin light that gets slower and goes out a moment before it opens. Over the village it comes out from behind the roofs.
void FireworksDrawing::draw_rocket(const Fireworks::Burst& burst) {
    constexpr float kFar = 2.7f, kPoints = 5, kEach = 6, kRoofs = 34, kOver = 62;  // in radii of an ordinary burst, steps, and pixels over the land
    const float bright = view_.bright * (1 - part_of(burst.age, -7, -2)) * mix(0.55f, 1, part_of(burst.age, -Fireworks::kRises, 0));
    const auto at = [&](float age) {
        const Fireworks::Place place = Fireworks::rocket(burst, age, view_.rises > 0 ? view_.rises : kFar / burst.size);
        Point point = point_of(place);
        if (view_.camera) point.shown *= part_of(std::fabs(view_.z - view_.ground) + place.z * view_.radius, kRoofs, kOver);
        return point;
    };
    Point last = at(burst.age);
    const float thin = 0.020f * view_.radius * view_.bold / burst.size;
    for (float i = 0; i < kPoints; i++) {
        const Point next = at(burst.age - (i + 1) * kEach);
        add_line({next, thin, bright * 0.8f * (1 - (i + 1) / kPoints)}, {last, thin, bright * 0.8f * (1 - i / kPoints)}, kEmber);
        last = next;
    }
    add_dot(at(burst.age), std::max(2.4f * thin, 1.8f * view_.pixel), mix(kEmber, kWhite, 0.5f), bright);
}

void FireworksDrawing::draw(const Fireworks::Burst& burst, const View& view) {
    view_ = view;
    is_flat_ = burst.kind == Fireworks::kTriangles || burst.kind == Fireworks::kHeart;
    number_ = burst.number;
    if (burst.age < 0) return draw_rocket(burst);
    const float heat = Fireworks::heat(burst.age), radius = view.radius, small = radius / std::max(burst.size, 1.0f) * view.bold;
    const Point middle = point_of({});
    if (view.halo > 0) add_dot(middle, 2.1f * radius, burst.colour(), view.halo * Fireworks::glow(burst));
    // The moment in which it opens
    constexpr float kOpens = 10, kTail = 0.9f, kPale = 0.08f;
    if (burst.age < kOpens) add_dot(middle, radius * (0.20f + 0.05f * burst.age), mix(burst.first, kWhite, 0.6f), view.bright * (1 - burst.age / kOpens));

    // Only the tails of a willow are so long that one sees them bend. Those of a ring grow late, or it would begin as a plate.
    const int count = Fireworks::sparks(burst.kind, view.is_plain), pieces = burst.kind != Fireworks::kWillow ? 1 : view.is_plain ? 3 : 5;
    const float longest = burst.kind == Fireworks::kRing ? 0.4f * burst.age : burst.age;
    const float head = std::max(0.036f * small, 1.4f * view.pixel), thick = 0.024f * small;
    for (int i = 0; i < count; i++) {
        const Fireworks::Spark spark = Fireworks::spark(burst, i, count);
        const Colour& own = spark.is_second ? burst.second : burst.first;
        const float bright = view.bright * Fireworks::shine(burst, spark);
        const Point at = point_of(Fireworks::place(burst, spark, burst.age));
        if (const float cracks = Fireworks::cracks(burst, spark); cracks > 0) add_star(at, small * (0.07f + 0.05f * spark.own), mix(own, kWhite, 0.6f), view.bright * cracks);
        if (bright <= 0) continue;
        const float tail = std::min(spark.tail, longest);
        Point last = at;
        for (int piece = 0; piece < pieces; piece++) {
            const float from = static_cast<float>(piece) / static_cast<float>(pieces), to = static_cast<float>(piece + 1) / static_cast<float>(pieces);
            const Point next = point_of(Fireworks::place(burst, spark, burst.age - to * tail));
            add_line({next, thick * (1 - 0.75f * to), kTail * bright * (1 - to)}, {last, thick * (1 - 0.75f * from), kTail * bright * (1 - from)}, own);
            last = next;
        }
        add_dot(at, head, mix(own, kWhite, kPale + (1 - kPale) * heat), bright);
        // Now and then one of them glints.
        const float glint = std::sin(burst.age * 0.21f + spark.own * 60);
        if (glint > 0.93f) add_star(at, head * 2.6f, mix(own, kWhite, 0.5f), bright * (glint - 0.93f) * 11);
    }
}

void FireworksDrawing::draw_over_roofs(const Frame& frame, Where where, const RoomModels& rooms, bool is_plain) {
    constexpr float kBehindStage = 0.6f, kChest = 10, kLeft = 0.42f;  // the last is what water shows of all light
    const OverRoofs& places = frame.lighting.over_roofs();
    known_.erase(std::remove_if(known_.begin(), known_.end(), [&](const Known& one) { return !places.find(one.number); }), known_.end());
    begin(where == kInMirror);
    for (const Fireworks::Burst& burst : frame.lighting.fireworks().bursts()) {
        const OverRoofs::Opened* const opened = places.find(burst.number);
        if (!opened) continue;
        View view;
        view.x = opened->x;
        view.y = opened->y;
        view.z = where == kInAir ? opened->z : 2 * opened->ground - opened->z;
        view.ground = opened->ground;
        view.radius = opened->radius;
        view.rises = (opened->z - opened->ground) / opened->radius;
        view.up = where == kInAir ? -1.0f : 1.0f;
        view.pixel = static_cast<float>(frame.camera.width()) / static_cast<float>(std::max(graphics_.port().width, 1));
        view.bright = (1 - kBehindStage * frame.stage.back) * (where == kOnWater ? kLeft : 1);
        view.halo = where == kInAir ? 0.10f * view.bright : where == kInMirror ? 0.4f * view.bright : 0;
        view.bold = where == kInAir ? 1.0f : 1.4f;
        view.is_plain = is_plain;
        view.camera = &frame.camera;
        if (where == kOnWater) view.water = &rooms;
        const Heroes::Place* const hero = frame.heroes.nearest(static_cast<double>(opened->x), static_cast<double>(opened->y));
        if (where == kInAir && hero) {
            const TiltedCamera::Point player = frame.camera.project(hero->x, hero->y - static_cast<double>(kChest), static_cast<double>(opened->ground));
            view.clear_x = static_cast<float>(player.x);
            view.clear_y = static_cast<float>(player.y);
        }
        draw(burst, view);
    }
    end();
}

}  // namespace beyond
