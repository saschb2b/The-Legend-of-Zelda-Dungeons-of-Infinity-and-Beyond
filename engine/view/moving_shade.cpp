#include "view/moving_shade.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "view/air_marks.h"
#include "view/figure_page.h"
#include "view/shade_maps.h"
#include "view/shader_tools.h"

namespace beyond {

namespace {

constexpr float kRise = static_cast<float>(kSolidRise);  // the height of a pixel of a picture that stands
constexpr double kStarts = AirMarks::kStarts, kFades = 9;  // so high something is in the air until it has a mark, and no shadow of the main light any more

// What flies above a floor does so, too.
bool throws_shade(const Stand& stand, bool upper) { return stand.has_shadow() && stand.low != upper; }

uint32_t channel_of(int channel, float strength) {
    return static_cast<uint32_t>(std::lround(std::clamp(strength, 0.0f, 1.0f) * 255)) << (8 * channel);
}

float part_of(float value, float from, float to) { return std::clamp((value - from) / (to - from), 0.0f, 1.0f); }

// The row of its picture that is next to its shadow: the lowest one, or that at the surface which it stands in.
double lowest_of(const Stand& stand) { return stand.wading.deep > 0 ? stand.spot.foot - stand.wading.deep : stand.touch.y - stand.touch.air; }

bool has_side(const Slant& fall) { return fall.across != 0 || fall.down != 0; }

float brightness(const Colour& colour) { return 0.30f * colour.red + 0.59f * colour.green + 0.11f * colour.blue; }

}  // namespace

// False if it throws nothing.
bool MovingShade::body_of(const Frame& frame, const Stand& stand, Body& body) {
    const double ground = stand.spot.y + stand.touch.y - stand.spot.foot;
    if (stand.form) {
        if (stand.cell.width == 0 || stand.twin) return false;
        const SolidThings::Hull& hull = frame.bodies.hull(stand);
        body.x = static_cast<float>(stand.left + stand.spot.aside) + hull.x;
        body.y = static_cast<float>(stand.spot.y) + hull.y;
        body.wide = hull.wide;
        body.deep = hull.deep;
        body.tall = hull.tall;
        body.right = hull.is_round ? 1.0f : 0.0f;
        return hull.tall > 0;
    }
    const Stand::Figure& figure = stand.figure;
    if (figure.cell.width == 0) return false;
    const Rectangle place = FigurePage::place_of(stand), part = FigurePage::part_of(stand);
    const float across = (part.right - part.left) / (place.right - place.left), down = (part.bottom - part.top) / (place.bottom - place.top);
    const float middle = static_cast<float>(stand.touch.x), lowest = static_cast<float>(lowest_of(stand)), half = static_cast<float>(std::max(stand.touch.half, 2.0));
    body.x = middle + static_cast<float>(stand.spot.aside);
    body.y = static_cast<float>(ground);
    body.wide = std::max(middle - place.left, place.right - middle);
    body.deep = std::clamp(half * 0.5f, 2.0f, 10.0f);
    body.tall = std::max(lowest - place.top, 1.0f) * kRise;
    body.picture[0] = part.left + (middle - place.left) * across;
    body.picture[1] = part.top + (lowest - place.top) * down;
    body.picture[2] = across;
    body.picture[3] = down / kRise;
    body.left = part.left;
    body.right = part.right;
    body.lies = stand.type->flight > 0;
    return true;
}

void MovingShade::draw(const Frame& frame, bool upper, bool lamps) {
    is_lower_ = !upper;
    graphics_.set_blend_factors(2, 4, 2, 6);  // shadows over each other are not darker than one
    draw_shadows(frame, upper, lamps);
    draw_large(frame, upper);
    draw_marks(frame, upper);
}

void MovingShade::draw_shadows(const Frame& frame, bool upper, bool lamps) {
    graphics_.set_shader(shaders_[ShaderSet::kMovingShade]);
    for (const Stand& stand : frame.stands) {
        Body body;
        if (!throws_shade(stand, upper) || !body_of(frame, stand, body)) continue;
        const float air = static_cast<float>(stand.touch.air), grounded = (1 - part_of(air, static_cast<float>(kStarts), static_cast<float>(kFades))) * stand.figure.seen;
        if (grounded <= 0 || body.lies) continue;
        const Lighting::Room& room = frame.lighting.room_at(static_cast<double>(body.x), static_cast<double>(body.y));
        if (room.index != room_) flush(frame);
        room_ = room.index;
        const Slant& fall = room.main.fall;
        const float high = air * kRise;
        if (has_side(fall) && room.open > 0) {
            Body moved = body;
            moved.x += fall.across * high;
            moved.y += fall.down * high;
            add(frame, moved, {fall.across, fall.down, std::max(fall.soft, 0.06f), 0.28f}, channel_of(3, grounded));
        }
        if (air < 2) draw_fires(frame, stand, body, lamps);
    }
    flush(frame);
    graphics_.set_shader(-1);
}

// Somebody who is too large for the page of figures has no picture there. So what he draws is laid down itself.
void MovingShade::draw_large(const Frame& frame, bool upper) {
    if (frame.lighting.open() <= 0) return;
    graphics_.set_shader(shaders_[ShaderSet::kShape]);
    put(graphics_, "Canvas", {1.0f / FigurePage::kWidth, 1.0f / FigurePage::kHeight});
    for (const Stand& stand : frame.stands) {
        if (stand.form || stand.figure.cell.width > 0 || stand.touch.half <= 0 || !throws_shade(stand, upper)) continue;
        const float grounded = 1 - part_of(static_cast<float>(stand.touch.air), static_cast<float>(kStarts), static_cast<float>(kFades));
        const Slant& fall = frame.lighting.room_at(stand.middle, stand.spot.y).main.fall;
        if (grounded <= 0 || !has_side(fall)) continue;
        const float foot = static_cast<float>(lowest_of(stand)), over_x = fall.across * kRise, over_y = fall.down * kRise;
        const float x = static_cast<float>(stand.spot.aside), y = static_cast<float>(stand.spot.y + stand.touch.y - stand.spot.foot);
        constexpr uint32_t kSoft = 0x30;
        graphics_.draw_shapes(stand.drawing, {{1, 0, 0, 0, -over_x, -over_y, 0, 0, 0, 0, 1, 0, x + foot * over_x, y + foot * over_y, 0, 1}}, channel_of(3, 0.8f * grounded) | kSoft);
    }
    graphics_.set_shader(-1);
}

// The four strongest lamps throw a shadow. The floor there lacks the light of that lamp, which is little where there are many. So it lacks some of all light
// as well: one sees in a room of fires how everything stands between them. Of these shadows one notices two at most, and where a third lamp gets as strong
// as the second they change softly.
void MovingShade::draw_fires(const Frame& frame, const Stand& stand, const Body& body, bool lamps) {
    constexpr float kLeast = 0.03f, kNear = 9, kFlame = 4, kLongest = 1 / kRise, kMore = 2.4f, kAtMost = 0.55f, kThird = 0.4f, kRed = 0.80f;
    const float z = static_cast<float>(stand.spot.z);
    const Lighting::Room& room = frame.lighting.room_at(static_cast<double>(body.x), static_cast<double>(body.y));
    Lamp::Arrival arrivals[Lamps::kShadows];
    float much[Lamps::kMost] = {}, all = brightness(room.mood.ambient) + brightness(room.mood.key) * room.main.from[2], third = 0, ranks[3] = {};
    for (int i = 0; i < Lamps::kMost; i++) {
        const Lamp& lamp = frame.lighting.lamps().at(i);
        const Lamp::Arrival arrival = lamp.arrive(body.x, body.y, z);
        much[i] = arrival.part * brightness(lamp.colour);
        all += much[i];
        if (i >= Lamps::kShadows) continue;
        arrivals[i] = arrival;
        if (frame.lighting.lamps().shadow(i) <= 0) continue;
        float here = much[i];
        for (float& rank : ranks) {
            if (here > rank) std::swap(here, rank);
        }
        third = ranks[2];
    }
    for (int i = 0; i < Lamps::kShadows; i++) {
        const Lamp& lamp = frame.lighting.lamps().at(i);
        if (much[i] < kLeast || (lamp.worn && stand.is_his())) continue;
        const Lamp::Arrival& arrival = arrivals[i];
        const float far = std::hypot(arrival.across, arrival.down), other = much[(i + 2) % Lamps::kShadows];
        // Right below one nothing falls to a side.
        const float there = frame.lighting.lamps().shadow(i) * part_of(much[i], kLeast, 3 * kLeast) * part_of(far, kNear, kNear + 6) * stand.figure.seen;
        const float rank = kThird + (1 - kThird) * part_of(much[i], third, third * 1.5f + 0.01f), part = much[i] / all;
        // Beside a lamp that shares its channel it only takes its own part of the light.
        const float strength = lamps ? there * rank * (much[i] / (much[i] + other)) : 0, more = std::min(part * kMore, kAtMost) * there * rank - part * strength;
        if (std::max(strength, more) <= 0.03f) continue;
        // A flame is never still, and so are the shadows that it throws.
        const float beat = frame.time * 0.11f + static_cast<float>(i) * 1.9f, turn = lamp.flame ? 0.022f * (std::sin(beat) + std::sin(beat * 1.7f + 1)) : 0;
        const float across = (-arrival.across + arrival.down * turn) / far, down = (-arrival.down - arrival.across * turn) / far;
        const float up = std::max(lamp.z - z, 10.0f), length = std::clamp(far / up * 0.42f, 0.16f, kLongest) * (1 + (lamp.flame ? 0.03f * std::sin(beat * 1.3f) : 0));
        add(frame, body, {across * length, down * length, std::clamp(kFlame / up, 0.06f, 0.18f), 0.50f}, channel_of(1 + i % 2, strength) | channel_of(0, more / kRed));
    }
}

void MovingShade::add(const Frame& frame, const Body& body, const Way& way, uint32_t colour) {
    if (count_ == kMost) flush(frame);
    float* const to = numbers_ + 4 * kNumbers * count_;
    // The shader divides by the way down.
    const float down = std::fabs(way.down) < 0.02f ? (way.down < 0 ? -0.02f : 0.02f) : way.down;
    const float values[4 * kNumbers] = {body.x, body.y, body.lies ? -1 : body.deep, body.tall, body.picture[0], body.picture[1], body.picture[2], body.picture[3],
                                        body.left, body.right, body.wide, 0, way.across, down, way.soft, way.fades};
    std::copy(std::begin(values), std::end(values), to);
    const float aside = way.soft * body.tall + 1.5f, over_x = way.across * body.tall, over_y = down * body.tall;
    const float left = body.x - body.wide - aside + std::min(over_x, 0.0f), right = body.x + body.wide + aside + std::max(over_x, 0.0f);
    const float top = body.y - body.deep - aside + std::min(over_y, 0.0f), bottom = body.y + body.deep + aside + std::max(over_y, 0.0f);
    const float number = static_cast<float>(count_);
    Vertex* const corner = corners_ + 4 * count_;
    corner[0] = {left, top, colour, number, 0};
    corner[1] = {right, top, colour, number, 0};
    corner[2] = {right, bottom, colour, number, 0};
    corner[3] = {left, bottom, colour, number, 0};
    count_++;
}

void MovingShade::flush(const Frame& frame) {
    if (count_ == 0) return;
    put(graphics_, "Bodies", numbers_);
    // Whoever has no other way to know it: where the shade of a wall lies already nothing gets darker.
    frame.shades.put_at(static_cast<double>(numbers_[0]), static_cast<double>(numbers_[1]), is_lower_);
    std::copy(corners_, corners_ + 4 * count_, graphics_.quads(count_, frame.figures.colours()));
    count_ = 0;
}

// Where something meets the floor its shadow begins, and it is darkest there. If the light has no side that is all of it, with a soft dark around that. What
// is in the air has its mark, as wide as it is, which only gets softer with the height. The top of a wall below it shows that as well (kMarkOnTop).
void MovingShade::draw_marks(const Frame& frame, bool upper) {
    constexpr float kTouch = 0.78f, kAround = AroundFoot::kDark;
    constexpr double kBeside = static_cast<double>(AroundFoot::kFar);
    graphics_.set_shader(shaders_[ShaderSet::kMark]);
    struct Core {  // so much of it is as dark as it gets
        float across, down;
        bool round;
    };
    const auto lay = [&](double x, double y, double wide, double deep, float strength, const Core& core) {
        const uint32_t colour = channel_of(0, strength) | channel_of(1, core.across) | (core.round ? 0xff0000u : 0) | channel_of(3, core.down);
        const float left = static_cast<float>(x - wide), right = static_cast<float>(x + wide), top = static_cast<float>(y - deep), bottom = static_cast<float>(y + deep);
        Vertex* const corner = graphics_.quads(1, frame.flat);
        corner[0] = {left, top, colour, -1, -1};
        corner[1] = {right, top, colour, 1, -1};
        corner[2] = {right, bottom, colour, 1, 1};
        corner[3] = {left, bottom, colour, -1, 1};
    };
    for (const Stand& stand : frame.stands) {
        AirMarks::Mark mark;
        if (AirMarks::find(frame.bodies, stand, mark) && (upper ? mark.on_upper : mark.on_lower)) lay(mark.x, mark.y, mark.half, mark.deep, mark.dark, {mark.core, mark.core, true});
        if (!throws_shade(stand, upper) || stand.twin || (stand.form ? stand.cell.width == 0 : stand.touch.half <= 0)) continue;
        const Slant& fall = frame.lighting.room_at(stand.middle, stand.spot.y).main.fall;
        const double across = static_cast<double>(fall.across), down = static_cast<double>(fall.down);
        const float air = static_cast<float>(stand.touch.air), up = part_of(air, static_cast<float>(kStarts), 4), seen = stand.figure.seen;
        const bool one_side = has_side(fall);
        const float touch = (one_side ? kTouch : kTouch + 0.08f) * (1 - up) * seen, around = one_side ? 0 : kAround * (1 - up) * seen;
        if (touch <= 0) continue;
        if (stand.form) {
            const SolidThings::Hull& hull = frame.bodies.hull(stand);
            if (hull.tall <= 0) continue;
            const double left = stand.left + stand.spot.aside, top = stand.spot.y;
            const auto stands_there = [&](double at_x, double at_y, double wide, double far, bool round) {
                // The edge of a long box is as soft at its ends as on its sides.
                const auto core = [&](double more, double part) {
                    const double least = std::min(wide, far), inside = least * (1 - part), x = round ? least : wide, y = round ? least : far;
                    return Core{static_cast<float>((x - inside) / (x + more)), static_cast<float>((y - inside) / (y + more)), round};
                };
                lay(at_x + across * 3, at_y + 0.5 + down * 2, wide + 2.4, far + 2.4, touch, core(2.4, 0.8));
                if (around > 0) lay(at_x, at_y + 1, wide + kBeside, far + kBeside, around, core(kBeside, static_cast<double>(AroundFoot::kCore)));
            };
            const std::vector<SolidFaces::Foot>& feet = frame.bodies.feet(stand);
            for (const SolidFaces::Foot& foot : feet) {
                constexpr double kEdge = static_cast<double>(AroundFoot::kEdge);
                stands_there(left + foot.x, top + foot.y, std::max(foot.wide - kEdge, 1.0), std::max(foot.deep - kEdge, 1.0), foot.round);
            }
            if (feet.empty()) stands_there(left + static_cast<double>(hull.x), top + static_cast<double>(hull.y), static_cast<double>(hull.wide), static_cast<double>(hull.deep), hull.is_round);
        } else {
            const double x = stand.touch.x + stand.spot.aside, y = stand.spot.y + stand.touch.y - stand.spot.foot, half = stand.touch.half, deep = std::clamp(half * 0.5, 2.0, 9.0);
            // Under a foot it is of no use, so it lies a little towards where the shadow goes, or towards us.
            lay(x + across * 4, y + 0.7 + down * 3, half + 2, deep + 2, touch, {0.42f, 0.42f, true});
            if (around > 0) lay(x, y + 1.5, half + kBeside, deep + kBeside * 0.7, around, {0.25f, 0.25f, true});
        }
    }
    graphics_.set_shader(-1);
}

}  // namespace beyond
