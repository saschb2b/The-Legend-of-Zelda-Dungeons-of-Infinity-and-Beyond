// How the shadows of what stands still follow the light of the village (shade_maps.h). It turns by a few hundredths of a pixel in a second, and nobody shall see
// that they are made one after the other. So a new map only gets what the main light changes, in steps that are small beside a picture, and is shown a strip of
// rows at a time, in several times if a slow computer has fallen behind.
#include <algorithm>
#include <cmath>
#include <utility>

#include "view/lighting.h"
#include "view/shade_maps.h"

namespace beyond {

namespace {

// In thousandths of a millisecond on a PC for every pixel: of a ray, and of what is only copied
constexpr float kTakes = 0.0012f, kCopies = 0.0003f, kNothing = 1;
// So far behind a map may be: where a house throws its shadow that is a tenth of a pixel.
constexpr float kBehind = 0.0015f;

float apart(const Slant& a, const Slant& b) { return std::max({std::fabs(a.across - b.across), std::fabs(a.down - b.down), std::fabs(a.soft - b.soft)}); }

}  // namespace

float ShadeMaps::follow(float time, bool at_once) {
    constexpr float kPortion = 1000;
    // There it does not wait either until everything is known that stands in the room beside one.
    rooms_.each([&](const RoomModel& room) {
        const Map* const map = at_once && lighting_ && Lighting::light_turns(room) ? find(room) : nullptr;
        if (!map || !map->number || apart(map->fall, fall_in(room)) <= kBehind) return;
        while (needs(room)) work_on(room, kPortion);
    });
    float took = 0;
    while (at_once || took < time) {
        if (glide_.index < 0 && !begin_glide()) break;
        took += glide();
    }
    return took;
}

// With the room in the picture whose map is furthest behind
bool ShadeMaps::begin_glide() {
    float furthest = kBehind;
    if (!lighting_) return false;
    rooms_.each([&](const RoomModel& room) {
        const Map* const map = find(room);
        if (!Lighting::light_turns(room) || !map || !map->is_done || !map->number || map->rains || !is_right(*map, room)) return;
        const Slant fall = fall_in(room);
        const float behind = apart(map->fall, fall);
        if (behind <= furthest) return;
        furthest = behind;
        glide_ = {};
        glide_.index = room.index;
        glide_.floor = room.floor;
        glide_.fall = fall;
    });
    return glide_.index >= 0;
}

float ShadeMaps::glide() {
    const RoomModel* room = nullptr;
    rooms_.each([&](const RoomModel& one) {
        if (one.index == glide_.index && one.floor == glide_.floor) room = &one;
    });
    Map* const map = room ? &look_at(*room) : nullptr;
    if (!map || !map->is_done || map->serial != room->serial) {
        glide_ = {};
        return kNothing;
    }
    Floor& floor = map->floors[glide_.upper];
    const auto go_on = [&](Glide::Part part) { glide_.part = part; };
    if (floor.texture) {
        switch (glide_.part) {
            case Glide::kHeights: return join(*room, map->beside, floor);
            case Glide::kRays:
                if (glide_.builder->step()) return RoomShadeBuilder::kFewPixels * kTakes;
                if (glide_.panes && glide_.panes->step()) return WindowShade::kTakes;
                {
                    // Once is enough where no edge moves by more than some of a pixel.
                    constexpr float kHigh = 60, kAtOnce = 0.12f, kMost = 8;
                    RoomShade shade = glide_.builder->take();
                    if (glide_.panes) shade.add_panes(glide_.panes->take());
                    glide_.builder.reset();
                    glide_.panes.reset();
                    std::swap(floor.shade, shade);
                    glide_.before = std::move(shade.points);
                    glide_.times = static_cast<int>(std::clamp(std::ceil(apart(map->fall, glide_.fall) * kHigh / kAtOnce), 1.0f, kMost));
                    glide_.time = glide_.row = 0;
                    go_on(Glide::kShown);
                    return kNothing;
                }
            case Glide::kShown:
                if (glide_.time < glide_.times) return show_rows(floor);
                glide_.before = {};
        }
    }
    if (!glide_.upper) {
        glide_.upper = true;
        go_on(Glide::kHeights);
        return kNothing;
    }
    // The smallest quality has to paint everything again that keeps some of it (structure.h).
    constexpr float kMuch = 0.01f;
    map->fall = glide_.fall;
    if (apart(map->numbered, map->fall) > kMuch) map->number = ++last_, map->numbered = map->fall;
    glide_ = {};
    return kNothing;
}

// The heights of the room, and then those of one room beside it after the other. They stay as long as somebody sees it. A room that is not in the map yet is
// not for here: what it throws comes softly, with a new map (work_on()).
float ShadeMaps::join(const RoomModel& room, const std::vector<int>& beside, Floor& floor) {
    const auto heights_of = [&](const RoomModel& of) -> const HeightMap& { return glide_.upper ? of.heights.upper : of.heights.lower; };
    const HeightMap& own = heights_of(room);
    const int margin = beside_of(glide_.fall);
    if (!floor.heights || floor.margin != margin) {
        floor.heights = std::make_unique<HeightMap>(with_beside(own, margin));
        floor.heights->take_in(own);
        floor.margin = margin;
        floor.joined.clear();
        floor.brinks.clear();
        return static_cast<float>(floor.heights->rises.size()) * kCopies;
    }
    const auto is_in = [](const std::vector<int>& rooms, const RoomModel& one) { return std::find(rooms.begin(), rooms.end(), one.serial) != rooms.end(); };
    for (const RoomModel* const other : find_beside(room).rooms) {
        if (is_in(floor.joined, *other) || !is_in(beside, *other)) continue;
        floor.brinks.raise(*floor.heights, noon_in(room), noon_in(room));
        floor.brinks.clear();
        floor.heights->take_in(heights_of(*other));
        floor.joined.push_back(other->serial);
        return static_cast<float>(floor.heights->rises.size()) * kCopies;
    }
    if (const float high = Lighting::has_hours(room) ? cliffs_of(room, own) : 0; high > 0) {
        if (!floor.brinks.are_found()) {
            floor.brinks.find(*floor.heights, high);
            return static_cast<float>(floor.heights->rises.size()) * kCopies;
        }
        floor.brinks.raise(*floor.heights, glide_.fall, noon_in(room));
    }
    glide_.builder = std::make_unique<RoomShadeBuilder>(*floor.heights, glide_.fall, margin, floor.shade);
    glide_.panes = panes_of(room, glide_.upper);
    glide_.part = Glide::kRays;
    return kNothing;
}

// Some rows of the new one, as far as it is there by now
float ShadeMaps::show_rows(Floor& floor) {
    constexpr int kRows = 32;
    const int rows = std::min(kRows, floor.height - glide_.row), part = 256 * (glide_.time + 1) / glide_.times;
    const size_t line = static_cast<size_t>(floor.width) * 4, first = static_cast<size_t>(glide_.row) * line, bytes = static_cast<size_t>(rows) * line;
    const uint8_t *const from = &glide_.before[first], *shown = &floor.shade.points[first];
    if (part < 256) {
        mixed_.resize(bytes);
        for (size_t i = 0; i < bytes; i++) mixed_[i] = static_cast<uint8_t>((from[i] * (256 - part) + shown[i] * part) >> 8);
        shown = mixed_.data();
    }
    // A room beside it has become known a moment ago, and what stands there still comes softly (turn()).
    const size_t turning = static_cast<size_t>(floor.first) * line, last = std::min(first + bytes, turning + floor.before.size());
    if (first < last && turning < last) {
        const int turned = static_cast<int>(std::lround(floor.turned * 256));
        if (shown != mixed_.data()) mixed_.assign(shown, shown + bytes);
        for (size_t i = std::max(first, turning); i < last; i++) mixed_[i - first] = static_cast<uint8_t>((floor.before[i - turning] * (256 - turned) + mixed_[i - first] * turned) >> 8);
        shown = mixed_.data();
    }
    graphics_.fill_texture(floor.texture, glide_.row, rows, shown);
    glide_.row += rows;
    if (glide_.row >= floor.height) glide_.row = 0, glide_.time++;
    return static_cast<float>(bytes) * kCopies;
}

}  // namespace beyond
