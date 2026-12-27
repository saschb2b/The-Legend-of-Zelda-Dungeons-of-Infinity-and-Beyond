#include "view/fire_shadows.h"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "view/figure_page.h"
#include "view/shader_tools.h"

namespace beyond {

namespace {

constexpr float kRise = static_cast<float>(kSolidRise);  // the height of a pixel of a picture that stands
constexpr float kLeaves = 1, kGone = 6;                  // who is so high in the air has less of a shadow here, and then none: his mark lies straight below him
constexpr float kSeen = 0.3f;                            // so bright a dark room is where one sees who stands there
constexpr float kFew = 0.02f;                            // of all light: too little to see its shadow

float part_of(float value, float from, float to) { return std::clamp((value - from) / (to - from), 0.0f, 1.0f); }

float smooth(float value, float from, float to) {
    const float part = part_of(value, from, to);
    return part * part * (3 - 2 * part);
}

float brightness(const Colour& colour) { return 0.30f * colour.red + 0.59f * colour.green + 0.11f * colour.blue; }

uint32_t channel_of(int lamp) { return 0xffu << (8 * (lamp % 4)); }
// Of red the shaders take that much. Green says how far on its way a corner is.
constexpr float kOfRed = 0.80f;
uint32_t part_in_red(float part, bool at_end) { return static_cast<uint32_t>(std::lround(part / kOfRed * 255)) | (at_end ? 0xff00u : 0); }

FireShadows::Around around(const Lighting::Room& room) {
    return {brightness(room.mood.ambient), brightness(room.mood.key) * room.main.from[2], room.open, room.from_fires(), room.main_from_fires()};
}

}  // namespace

void FireShadows::open(Quality quality, const Size& part) {
    if (!is_full(quality)) return;
    part_ = part;
    canvas_ = graphics_.add_surface(kPictures * part.width / kCoarse, part.height / kCoarse);
    outlines_ = graphics_.add_surface(kColumns, kRows);
    graphics_.set_fleeting(canvas_);
    graphics_.set_fleeting(outlines_);
    is_clear_ = false;
}

void FireShadows::close() {
    if (canvas_) graphics_.remove_texture(canvas_);
    if (outlines_) graphics_.remove_texture(outlines_);
    canvas_ = outlines_ = 0;
    for (std::vector<Cast>& casts : casts_) casts.clear();
}

bool FireShadows::has_any() const {
    return std::any_of(std::begin(casts_), std::end(casts_), [](const std::vector<Cast>& casts) { return !casts.empty(); });
}

void FireShadows::draw(const Frame& frame) {
    find(frame);
    if (!canvas_ || (!has_any() && is_clear_ && !graphics_.is_blank(canvas_))) return;
    is_clear_ = !has_any();
    draw_outlines(frame);
    graphics_.set_target(canvas_);
    graphics_.clear(0);
    graphics_.set_blend_most();
    const Rectangle& seen = frame.atlas.above;
    for (int picture = 0; picture < kPictures; picture++) {
        const int width = part_.width / kCoarse, height = part_.height / kCoarse;
        graphics_.set_view(seen.left, seen.top, seen.right - seen.left, seen.bottom - seen.top, {picture * width, 0, width, height});
        draw_all(casts_[picture]);
    }
    graphics_.set_blend_factors(5, 6, 2, 6);
    graphics_.reset_target();
}

void FireShadows::lay(bool upper) const {
    graphics_.set_blend_factors(2, 4, 2, 6);  // Where two cross it is darker, but never black.
    draw_all(casts_[upper ? 1 : 0]);
}

void FireShadows::draw_all(const std::vector<Cast>& casts) const {
    if (casts.empty()) return;
    graphics_.set_filter(true);
    graphics_.set_shader(shaders_[ShaderSet::kFireShadow]);
    for (size_t from = 0; from < casts.size(); from += kMost) {
        const size_t count = std::min<size_t>(casts.size() - from, kMost);
        float numbers[kMost * ThrownShadow::kNumbers] = {};
        for (size_t i = 0; i < count; i++) std::copy(std::begin(casts[from + i].shadow.numbers), std::end(casts[from + i].shadow.numbers), numbers + i * ThrownShadow::kNumbers);
        put(graphics_, "Thrown", numbers);
        Vertex* corner = graphics_.quads(static_cast<int>(count), canvas_ ? outlines_ : graphics_.plain().texture);
        for (size_t i = 0; i < count; i++) {
            const Cast& cast = casts[from + i];
            const uint32_t colours[] = {cast.begins, cast.ends, cast.ends, cast.begins};
            for (int j = 0; j < 4; j++) *corner++ = {cast.shadow.corners[j][0], cast.shadow.corners[j][1], colours[j], static_cast<float>(i), 0};
        }
    }
    graphics_.set_shader(-1);
    graphics_.set_filter(false);
}

void FireShadows::find(const Frame& frame) {
    for (std::vector<Cast>& casts : casts_) casts.clear();
    bodies_.clear();
    rows_.clear();
    for (auto& floor : taken_) std::fill(std::begin(floor), std::end(floor), 0.0f);
    const Lamps& known = frame.lighting.lamps();
    if (known.at(0).sum() <= 0 || frame.atlas.is_tall() || frame.lighting.rain()) return;
    find_bodies(frame);
    if (bodies_.empty()) return;
    Lamp lamps[Lamps::kMost];
    for (int i = 0; i < Lamps::kMost; i++) {
        Lamp& lamp = lamps[i] = known.at(i);
        lamp.y -= lamp.before;
    }
    for (const LitBody& body : bodies_) {
        const Lighting::Room& room = frame.lighting.room_at(static_cast<double>(body.x), static_cast<double>(body.y));
        Cast casts[Lamps::kMost];
        bool falls[Lamps::kMost];
        for (int i = 0; i < Lamps::kMost; i++) {
            casts[i] = {{}, i, channel_of(i), channel_of(i)};
            falls[i] = lamps[i].sum() > 0 && !lamps[i].broad && casts[i].shadow.fall(lamps[i], room.closed ? lamps[i].wide() : lamps[i].reach, body);
            if (falls[i] && canvas_) casts[i].shadow.climb(find_climb(casts[i].shadow, body));
        }
        if (!canvas_) take_of_all(known, around(room), body, casts, falls);
        for (int i = 0; i < Lamps::kMost; i++) {
            if (!falls[i]) continue;
            taken_[body.low ? 0 : 1][i] += casts[i].shadow.takes;
            casts_[(canvas_ ? i / 4 * 2 : 0) + (body.low ? 0 : 1)].push_back(casts[i]);
        }
    }
}

// How much of all light each shadow of that body takes in the lighter qualities, and which of them are none.
void FireShadows::take_of_all(const Lamps& lamps, const Around& room, const LitBody& body, Cast (&casts)[Lamps::kMost], bool (&falls)[Lamps::kMost]) const {
    float shares[Lamps::kMost], strong[Lamps::kMost] = {}, counts[Lamps::kMost], lit[Lamps::kMost][3];
    find_shares(lamps, room, body.x, body.y, body.floor, shares);
    const RoomModel* const model = rooms_.room_at(static_cast<double>(body.x), static_cast<double>(body.y));
    for (int i = 0; i < Lamps::kMost; i++) {
        falls[i] = falls[i] && shares[i] > 0;
        if (!falls[i]) continue;
        std::fill(std::begin(lit[i]), std::end(lit[i]), 1.0f);
        if (model && lamps.at(i).fixed) find_lit(body.low ? model->heights.lower : model->heights.upper, casts[i].shadow, body, lamps.at(i), lit[i]);
        strong[i] = shares[i] * lit[i][0];
    }
    find_counts(strong, counts);
    for (int i = 0; i < Lamps::kMost; i++) {
        if (!falls[i]) continue;
        const Taken taken = find_taken(lamps, room, body, casts[i].shadow, i, shares[i], counts[i], lit[i]);
        falls[i] = taken.begins > 0 || taken.ends > 0 || taken.bends > 0;
        casts[i].begins = part_in_red(taken.begins, false);
        casts[i].ends = part_in_red(taken.ends, true);
        casts[i].shadow.numbers[ThrownShadow::kBends] = taken.bends / kOfRed;
    }
}

// Nobody throws a second shadow in that of a counter or a wall. The best qualities know for every pixel what stands still there (lamp_shade.h). Here some rays through the whole
// width of the shadow tell it.
void FireShadows::find_lit(const HeightMap& heights, const ThrownShadow& shadow, const LitBody& body, const Lamp& lamp, float (&lit)[3]) {
    constexpr int kRays = 9;
    constexpr float kStep = 4, kOwn = 16;          // so close to a lamp all belongs to it
    constexpr float kFades = 32, kDiffers = 0.2f;  // in so many pixels behind the front of something the shadow is gone: at once it would jump while its owner walks
    constexpr float kFoot = 8;                     // so high the foot of a wall is, where he throws it as on the floor before that
    const float x = shadow.numbers[0], y = shadow.numbers[1], high = shadow.numbers[2], steep = shadow.numbers[8], across = shadow.numbers[12], down = shadow.numbers[13];
    const float from = (body.x - x) * across + (body.y - y) * down, till = (shadow.corners[1][0] - x) * across + (shadow.corners[1][1] - y) * down;
    const float ground = heights.for_lamps_at(static_cast<double>(body.x), static_cast<double>(body.y));
    float dark[kRays][3];
    const auto go = [&](int ray) {
        const float turned = steep * (static_cast<float>(ray) * 0.2f - 0.8f), to_x = across - turned * down, to_y = down + turned * across;
        float steepest = -high, at = kOwn + lamp.before + lamp.around / 2, was = from, foot = 0;  // how much higher than the lamp all before that place is, for each pixel of the way
        const auto pass = [&] {
            const float rises = heights.for_lamps_at(static_cast<double>(x + to_x * at), static_cast<double>(y + to_y * at)) - ground;
            steepest = std::max(steepest, (rises - high) / at);
            foot = std::clamp(rises, 0.0f, kFoot);
        };
        const auto shade = [&](float there) { return part_of(high + steepest * there - foot, 0, FireShade::kSoft); };
        for (; at < from; at += kStep) pass();
        foot = 0;
        float now = dark[ray][0] = shade(from);
        const auto fade = [&](float there) {
            now += std::clamp(shade(there) - now, (was - there) / kFades, (there - was) / kFades);
            was = there;
        };
        for (int place = 1; place < 3; place++) {
            const float there = from + (till - from) * 0.5f * static_cast<float>(place);
            for (; at < there; at += kStep) {
                pass();
                fade(at);
            }
            fade(there);
            dark[ray][place] = now;
        }
    };
    for (int ray = 0; ray < kRays; ray += 2) go(ray);
    for (int ray = 1; ray < kRays; ray += 2) {  // Between two that are alike there is nothing new.
        const float *const one = dark[ray - 1], *const other = dark[ray + 1];
        for (int place = 0; place < 3; place++) dark[ray][place] = (one[place] + other[place]) / 2;
        if (std::max({std::fabs(one[0] - other[0]), std::fabs(one[1] - other[1]), std::fabs(one[2] - other[2])}) > kDiffers) go(ray);
    }
    for (int place = 0; place < 3; place++) {
        lit[place] = 1;
        for (int ray = 0; ray < kRays; ray++) lit[place] -= dark[ray][place] * static_cast<float>(5 - std::abs(ray - 4)) / 25;
    }
}

// Whether something stands behind a body, so close that its shadow gets up there: 1 for all of it.
float FireShadows::find_climb(const ThrownShadow& shadow, const LitBody& body) const {
    constexpr float kRays[] = {1, 2, 3, 2, 1}, kSum = 9, kStep = 3, kHigh = 3, kNear = 1.5f, kFar = 2;  // the last two as in thrown_shadow.cpp: times its own height
    const RoomModel* const room = rooms_.room_at(static_cast<double>(body.x), static_cast<double>(body.y));
    if (!room) return 0;
    const HeightMap& heights = body.low ? room->heights.lower : room->heights.upper;
    const float x = shadow.numbers[0], y = shadow.numbers[1], steep = shadow.numbers[8], across = shadow.numbers[12], down = shadow.numbers[13];
    const float behind = body.shape == LitBody::kFigure ? 0 : std::fabs(across) * body.wide + std::fabs(down) * body.deep, begins = (body.x - x) * across + (body.y - y) * down + behind;
    const auto counts = [&](float gone) { return 1 - part_of(gone / body.tall, kNear, kFar); };
    float climbs = 0;
    for (int i = 0; i < 5; i++) {
        const float turned = steep * 0.4f * static_cast<float>(i - 2), to_x = across - turned * down, to_y = down + turned * across;
        for (float gone = kStep; gone < kFar * body.tall; gone += kStep) {
            if (heights.at(static_cast<double>(x + to_x * (begins + gone)), static_cast<double>(y + to_y * (begins + gone))) < kHigh) continue;
            climbs += kRays[i] / kSum * counts(gone);
            break;
        }
    }
    for (const LitBody& other : bodies_) {
        if (&other == &body || other.shape == LitBody::kFigure || other.low != body.low || other.tall < kHigh) continue;
        const float from_x = other.x - x, from_y = other.y - y, along = from_x * across + from_y * down, half = std::max(other.wide, other.deep);
        if (along <= begins) continue;
        climbs = std::max(climbs, counts(along - half - begins) * (1 - part_of(std::fabs(from_y * across - from_x * down) - steep * along, -half, half)));
    }
    return climbs;
}

void FireShadows::find_shares(const Lighting& lighting, float x, float y, float floor, float (&shares)[Lamps::kMost]) {
    find_shares(lighting.lamps(), around(lighting.room_at(static_cast<double>(x), static_cast<double>(y))), x, y, floor, shares);
}

void FireShadows::find_shares(const Lamps& lamps, const Around& room, float x, float y, float floor, float (&shares)[Lamps::kMost]) {
    constexpr float kNoSide = 0.1f, kComesBack = 0.5f;  // as in shaders.h
    float all = 0, fires = 0, filling = 0, back[Lamps::kMost];
    for (int i = 0; i < Lamps::kMost; i++) {
        const Lamp& lamp = lamps.at(i);
        const float bright = brightness(lamp.colour);
        all += shares[i] = lamp.arrive(x, y, floor).part * bright;
        if (lamp.broad) filling += shares[i];
        fires += back[i] = lamp.thrown_back(x, y, floor) * bright;
    }
    // As with_lamps, light_up and seen_light in shaders.h
    const float dark = 0.92f * (1 - room.open), near = smooth(all, 0, 0.36f), scale = 1 + ((0.70f + 0.50f * all) * near / std::max(all, 0.02f) - 1) * dark, taken = 1 - 0.72f * dark * near;
    const float air = room.everywhere * taken, main = room.main * taken, light = std::max(air + main + all * scale, 0.01f);
    const float thrown_back = ((air + filling * scale) * room.from_fires + main * room.main_from_fires) / (fires + kNoSide);
    const float direct = scale - room.everywhere * (1 - taken) * kComesBack / std::max(all, 0.01f);
    for (int i = 0; i < Lamps::kMost; i++) shares[i] = lamps.at(i).broad ? 0 : std::max(shares[i] * direct + back[i] * thrown_back, 0.0f) / light;
}

float FireShadows::seen_part(float part, float open) {
    constexpr float kClear = 1.4f, kDeep = 0.6f, kSoft = 0.2f;  // as in shaders.h
    const float seen = (1 - part) * (1 - kClear * part * (1 - part)), deep = std::max(kDeep - seen, 0.0f);
    return 1 - seen - (0.08f + 0.92f * open) * deep * deep / (deep + kSoft);
}

void FireShadows::find_counts(const float (&shares)[Lamps::kMost], float (&counts)[Lamps::kMost]) {
    constexpr float kThird = 0.25f;
    float ranks[3] = {};
    for (float here : shares) {
        for (float& rank : ranks) {
            if (here > rank) std::swap(here, rank);
        }
    }
    for (int i = 0; i < Lamps::kMost; i++) counts[i] = kThird + (1 - kThird) * part_of(shares[i], ranks[2], ranks[2] * 1.5f + 0.01f);
}

// Further away from a flame there is less of its light, but of all others, too. So it takes as much for a long way and then soon no more: three places have to be right. Where all light
// of that lamp ends nothing is left of its shadow either, or it would end with an edge.
FireShadows::Taken FireShadows::find_taken(const Lamps& lamps, const Around& room, const LitBody& body, const ThrownShadow& shadow, int lamp, float share, float counts, const float (&lit)[3]) {
    constexpr float kWare = 0.5f;  // Every ware of a trader stands between two fires, and all their shadows together would take the light from the carpet.
    const auto takes = [&](float part) { return std::clamp((seen_part(part * counts, room.open) - kFew) * (body.ware ? kWare : 1), 0.0f, kMostTaken); };
    const auto takes_at = [&](float part) {
        float at[2], shares[Lamps::kMost];
        for (int i = 0; i < 2; i++) at[i] = ((shadow.corners[0][i] + shadow.corners[3][i]) * (1 - part) + (shadow.corners[1][i] + shadow.corners[2][i]) * part) / 2;
        find_shares(lamps, room, at[0], at[1], body.floor, shares);
        return takes(shares[lamp]);
    };
    const float begins = takes(share) * lit[0], ends = takes_at(1) * lit[2];
    return {begins, ends, 4 * takes_at(0.5f) * lit[1] - 2 * (begins + ends)};
}

// --- Who stands there ------------------------------------------------------------------------------------------------

void FireShadows::find_bodies(const Frame& frame) {
    for (const Stand& stand : frame.stands) {
        if (!stand.has_shadow() || stand.twin || stand.type->shines()) continue;  // One flame throws no shadow in the light of another.
        LitBody body;
        // Whom the game hides in the dark nothing tells of either.
        body.there = (1 - part_of(static_cast<float>(stand.touch.air), kLeaves, kGone)) * part_of(frame.lighting.shown_at(stand.middle, stand.spot.y), 0, kSeen);
        body.low = stand.low;
        body.floor = stand.low ? kLowerFloor : 0;
        body.whose = stand.instance;
        body.his = stand.is_his();
        body.ware = stand.priced;
        if (body.there <= 0) continue;
        if (stand.form) {
            if (stand.cell.width == 0) continue;
            const SolidThings::Hull& hull = frame.bodies.hull(stand);
            body.shape = hull.is_round ? LitBody::kRound : LitBody::kBox;
            body.x = static_cast<float>(stand.left + stand.spot.aside) + hull.x;
            body.y = static_cast<float>(stand.spot.y) + hull.y;
            body.wide = hull.wide;
            body.deep = hull.deep;
            body.tall = hull.tall;
        } else {
            add_figure(stand, body);
        }
        if (body.tall > 1 && body.there > 0) bodies_.push_back(body);
    }
    join_boxes();
}

void FireShadows::add_figure(const Stand& stand, LitBody& body) {
    body.x = static_cast<float>(stand.touch.x + stand.spot.aside);
    body.y = static_cast<float>(stand.spot.y + stand.touch.y - stand.spot.foot);
    // The row of his picture that is next to his shadow: the lowest one, or that at the surface which he stands in.
    const float lowest = static_cast<float>(stand.wading.deep > 0 ? stand.spot.foot - stand.wading.deep : stand.touch.y - stand.touch.air);
    const Stand::Figure& figure = stand.figure;
    if (figure.cell.width == 0) {
        // Somebody who is too large for the page of figures has no picture there.
        const Graphics::Extent extent = graphics_.extent_of(stand.drawing);
        body.shape = LitBody::kRound;
        body.wide = static_cast<float>(stand.touch.half);
        body.deep = body.wide * 0.6f;
        body.tall = extent.part.bottom > extent.part.top ? std::max(lowest - extent.part.top, 0.0f) * kRise * 0.8f : 0;
        return;
    }
    const Rectangle place = FigurePage::place_of(stand), part = FigurePage::part_of(stand);
    const float middle = static_cast<float>(stand.touch.x), tall = lowest - place.top;
    const int row = static_cast<int>(rows_.size() / 4);
    if (row >= kRows || tall < 2) return;
    body.shape = LitBody::kFigure;
    body.there *= figure.seen;
    body.wide = std::max(middle - place.left, place.right - middle);
    body.deep = static_cast<float>(stand.touch.half);
    body.tall = tall * kRise;
    body.row = (static_cast<float>(row) + 0.5f) / kRows;
    body.reach = std::max(body.wide + 1, static_cast<float>(kColumns) / 2);
    constexpr float kHalf = static_cast<float>(kColumns) / 2;
    const float scale = kHalf / body.reach, left = kHalf + (place.left - middle) * scale, right = kHalf + (place.right - middle) * scale, top = static_cast<float>(row);
    const uint32_t how = std::min(static_cast<uint32_t>(std::lround(tall * static_cast<float>(figure.fine))), 255u) | static_cast<uint32_t>(figure.fine) << 8 | 0xff000000u;
    rows_.insert(rows_.end(), {{left, top, how, part.left, part.top}, {right, top, how, part.right, part.top},
                               {right, top + 1, how, part.right, part.top}, {left, top + 1, how, part.left, part.top}});
}

// Blocks in a row are one body. Between two shadows that end beside each other there would be a line of light, and each would darken the next one. In a dark room one sees them
// as well as the light around them, which is not quite the same for both.
void FireShadows::join_boxes() {
    constexpr float kAsMuch = 0.3f;
    const auto is_box = [](const LitBody& body) { return body.shape == LitBody::kBox && !body.his; };
    const auto are_close = [](float a, float b, float most) { return std::fabs(a - b) <= most; };
    for (size_t i = 0; i < bodies_.size(); i++) {
        for (size_t j = i + 1; is_box(bodies_[i]) && j < bodies_.size(); j++) {
            LitBody &a = bodies_[i], &b = bodies_[j];
            if (!is_box(b) || a.low != b.low || !are_close(a.tall, b.tall, 1) || !are_close(a.there, b.there, kAsMuch)) continue;
            const bool beside = are_close(a.y, b.y, 0.6f) && are_close(a.deep, b.deep, 0.6f) && std::fabs(a.x - b.x) <= a.wide + b.wide + 1;
            const bool behind = are_close(a.x, b.x, 0.6f) && are_close(a.wide, b.wide, 0.6f) && std::fabs(a.y - b.y) <= a.deep + b.deep + 1;
            if (!beside && !behind) continue;
            const float left = std::min(a.x - a.wide, b.x - b.wide), right = std::max(a.x + a.wide, b.x + b.wide);
            const float top = std::min(a.y - a.deep, b.y - b.deep), bottom = std::max(a.y + a.deep, b.y + b.deep);
            a.x = (left + right) / 2;
            a.y = (top + bottom) / 2;
            a.wide = (right - left) / 2;
            a.deep = (bottom - top) / 2;
            a.there = std::max(a.there, b.there);
            a.ware = a.ware && b.ware;
            a.whose = -1;
            bodies_.erase(bodies_.begin() + static_cast<ptrdiff_t>(j));
            j = i;  // It may touch now what it did not before.
        }
    }
}

void FireShadows::draw_outlines(const Frame& frame) {
    graphics_.set_target(outlines_);
    graphics_.set_view(0, 0, kColumns, kRows, {0, 0, kColumns, kRows});
    graphics_.clear(0);  // Without a figure as well: boxes are drawn with it, too, and it must not be that of an older picture.
    if (!rows_.empty()) {
        graphics_.set_blending(false);
        graphics_.set_shader(shaders_[ShaderSet::kOutline]);
        put(graphics_, "Canvas", {1.0f / FigurePage::kWidth, 1.0f / FigurePage::kHeight, kRise});
        std::copy(rows_.begin(), rows_.end(), graphics_.quads(static_cast<int>(rows_.size() / 4), frame.figures.colours()));
        graphics_.set_shader(-1);
        graphics_.set_blending(true);
    }
    graphics_.reset_target();
}

ShadeOfLamps FireShadows::at(double x, double y, bool lower, int without) const {
    ShadeOfLamps all;
    for (int i = 0; i < (canvas_ ? 2 : 1); i++) {
        for (const Cast& cast : casts_[2 * i + (lower ? 0 : 1)]) {
            if (cast.shadow.whose >= 0 && cast.shadow.whose == without) continue;
            float& until = all.until[cast.lamp];
            until = std::max(until, cast.shadow.until(static_cast<float>(x), static_cast<float>(y)));
        }
    }
    return all;
}

}  // namespace beyond
