#include "view/shadows.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "view/openings.h"
#include "view/returned_light.h"
#include "view/shade_maps.h"
#include "view/shader_tools.h"
#include "view/window_light.h"

namespace beyond {

namespace {

constexpr float kRagged = 1.35f;  // the edges of a hole in a roof reach so far beyond its size

bool has_floor(const Relief& relief, bool upper) {
    return upper ? !relief.tall : relief.tall || relief.below || !relief.depths.empty();
}

uint32_t channel_of(int channel, float strength) {
    return static_cast<uint32_t>(std::lround(std::clamp(strength, 0.0f, 1.0f) * 255)) << (8 * channel);
}

}  // namespace

void Shadows::open(Quality quality, const Atlas& atlas) {
    quality_ = quality;
    size_ = FloorPair::size(atlas);
    kept_ = size_.height / 2;
    thrown_rows_ = size_.height / 4;
    prints_ = 2 * size_.height;
    below_ = !is_full(quality) ? 0 : atlas.is_tall() ? kNoPrints : kept_ + thrown_rows_ + prints_;
    past_ = 0;
    add_canvas();
    storm_.open(quality, size_);
    leaves_.open();
    lamps_.open(quality, atlas.part);
    fires_.open(quality, atlas.part);
    thrown_.open(quality, atlas.part);
}

void Shadows::add_canvas() {
    if (canvas_) graphics_.remove_texture(canvas_);
    const Size whole = size();
    canvas_ = graphics_.add_surface(whole.width, whole.height);
    graphics_.set_fleeting(canvas_);
}

// In the lighter qualities it has the light of windows once more below the floors (draw_past), but only while there is a room with such light. A taller canvas has its points a hair
// elsewhere, and so nothing of this is seen where that light is settled.
void Shadows::fit_past(const Frame& frame) {
    bool any = false;
    if (!is_full(quality_)) {
        rooms_.each([&](const RoomModel& room) {
            any = any || (!room.is_settled() && (frame.lighting.room(room.index).sunlight.has_sun() || frame.lighting.rounds(room.index).is_there()));
        });
    }
    const int past = any ? size_.height / 2 : 0;
    if (past == past_) return;
    past_ = past;
    add_canvas();
}

void Shadows::resize(const Atlas& atlas) {
    close();
    open(quality_, atlas);
}

void Shadows::close() {
    maps_.close();
    storm_.close();
    leaves_.close();
    lamps_.close();
    fires_.close();
    thrown_.close();
    if (canvas_) graphics_.remove_texture(canvas_);
    if (arch_) graphics_.remove_texture(arch_);
    canvas_ = arch_ = 0;
}

void Shadows::draw(const Frame& frame, const Structure& structure, const AllPrints& prints, double print_size, const Thinning* thinning) {
    has_walls_ = false;
    const bool all_in_one = is_full(quality_), storms = frame.lighting.rain();
    bool has_lower = all_in_one || rooms_.has_part(Relief::kLowerRim, -1e9, 1e9) || rooms_.has_part(Relief::kLower, -1e9, 1e9);
    rooms_.each([&](const RoomModel& room) {
        has_walls_ = has_walls_ || room.relief.walls;
        has_lower = has_lower || room.relief.tall || room.relief.below || !room.relief.depths.empty() || room.lava.right > room.lava.left;
    });
    for (size_t i = 0; !has_lower && i < frame.stands.size(); i++) has_lower = frame.stands[i].low;
    fit_past(frame);
    fires_.draw(frame);
    if (all_in_one) {
        lamps_.find_roaming(frame);
        draw_between_walls(frame);  // both are a part of that canvas
    }
    if (storms) storm_.prepare(frame);
    else if (!all_in_one) lake_pattern(frame);
    graphics_.set_target(canvas_);
    graphics_.clear(0);
    graphics_.set_filter(true);
    if (storms) storm_.draw(frame);
    else FloorPair::each(frame.atlas, [&](bool upper) {
        if (!upper && !has_lower) return;
        FloorPair::use(graphics_, frame.atlas, upper);
        if (!all_in_one) {
            // An eye behind the player sees a part of it. What the floors throw back (thrown_light.h) takes some more from around that.
            if (frame.camera.is_around()) graphics_.set_clip(FloorPair::seen(frame.camera, frame.atlas.above, {upper ? size_.width / 2 : 0, 0, size_.width / 2, size_.height}, 96));
            draw_still(frame, structure, upper);
            if (thinning) make_faint(*thinning);
            draw_sunlight(frame, upper);
            fires_.lay(frame, upper);
        }
        draw_leaves(frame, upper);
        moving_.draw(frame, upper);
        frame.lighting.passing_shade.draw(graphics_, shaders_);
        for (const Heroes::Place& hero : frame.heroes) {
            if (!all_in_one && frame.lighting.room_at(hero.x, hero.y).snows) mark(prints[static_cast<size_t>(hero.hero)], print_size);
        }
    });
    graphics_.set_clip({});
    if (all_in_one) {
        if (below_ > kNoPrints) add_walls(frame);
        press(frame, prints, print_size);
    } else if (!storms && past_ > 0) {
        draw_past(frame);
    }
    graphics_.reset_target();
    if (!all_in_one) draw_between_walls(frame);  // it reads that canvas
    graphics_.set_filter(false);
}

void Shadows::draw_between_walls(const Frame& frame) {
    if (!has_walls_) return;
    maps_.update();
    lamps_.draw(frame);
    thrown_.draw(frame, maps_, lamps_, canvas_, {mapping(frame.atlas, false), mapping(frame.atlas, true)});
}

FloorPair::Mapping Shadows::mapping(const Atlas& atlas, bool upper) const {
    FloorPair::Mapping on = FloorPair::mapping(atlas, upper);
    const float part = static_cast<float>(size_.height) / static_cast<float>(size_.height + below_ + past_);
    on.numbers[1] *= part;
    on.numbers[3] *= part;
    return on;
}

void Shadows::put_kept(float part) const {
    put_texture(graphics_, "Shadow", canvas(), Graphics::kFiltered);
    put(graphics_, "KeptHere", has_kept() ? part : 0);
}

void Shadows::put_there(const Frame& frame, const RoomModel& room, bool upper, float kept) const {
    put(graphics_, "OnFloor", mapping(frame.atlas, upper).numbers);
    put(graphics_, "Floor", upper ? 0 : kLowerFloor);
    const Lighting::Room& light = frame.lighting.room(room.index);
    if (light.rain) put(graphics_, "Fall", {1, 1});
    else put(graphics_, "Fall", {light.main.fall.across, light.main.fall.down});
    frame.shades.put(room, upper);
    put_kept(kept);
}

// An eye behind the player is so close to them that it would see the points of that canvas. It has only those around him, which lie closer together. Each stays where it is in the
// room, or the edges of the prints would crawl while he walks.
Shadows::Part Shadows::printed(const Frame& frame) const {
    const Atlas& atlas = frame.atlas;
    Part there{atlas.x, atlas.y, static_cast<float>(atlas.part.width), static_cast<float>(atlas.part.height)};
    if (!frame.camera.is_around() || frame.heroes.empty()) return there;
    const auto around = [](double at, float& from, float& size, int points) {
        constexpr float kFiner = 2, kLeast = 384;
        const float first = from, whole = size;
        size = std::min(std::max(whole / kFiner, kLeast), whole);
        const float point = size / static_cast<float>(points);
        from = std::clamp(std::floor((static_cast<float>(at) - size / 2) / point) * point, first, first + whole - size);
    };
    around(frame.heroes.first().x, there.left, there.width, size_.width);
    around(frame.heroes.first().y, there.top, there.height, prints_);
    return there;
}

void Shadows::put_prints(const Frame& frame) const {
    if (frame.camera.is_around()) {
        const Atlas& atlas = frame.atlas;
        const Part there = printed(frame);
        put(graphics_, "Printed", {(atlas.x - there.left) / there.width, (atlas.y - there.top) / there.height, static_cast<float>(atlas.part.width) / there.width, static_cast<float>(atlas.part.height) / there.height});
    }
    const float all = static_cast<float>(size_.height + below_);
    if (below_ > kNoPrints) put(graphics_, "OnPrints", {static_cast<float>(size_.height + below_ - prints_) / all, static_cast<float>(prints_) / all});
    else put(graphics_, "OnPrints", {static_cast<float>(size_.height + below_ / 2) / all, 0});
}

// What stands still. The best qualities ask for it at every pixel, and the smallest one has it in the skins of the rooms as soon as there are any (structure.h).
// Only the boards of a bridge lie over these.
void Shadows::draw_still(const Frame& frame, const Structure& structure, bool upper) {
    graphics_.set_shader(shaders_[ShaderSet::kStillOnFloor]);
    graphics_.set_blending(false);
    rooms_.each([&](const RoomModel& room) {
        if (!structure.keeps_shade(room, upper)) {
            frame.shades.show(room, upper, {static_cast<float>(room.left), static_cast<float>(room.top), static_cast<float>(room.right), static_cast<float>(room.bottom)});
        } else {
            for (const Props::Boards& boards : room.props.boards) {
                if (boards.lower != upper) frame.shades.show(room, upper, boards.place);
            }
        }
    });
    graphics_.set_blending(true);
    graphics_.set_shader(-1);
}

// The best qualities do so at every pixel (kReliefFull). The smallest one cannot: there the shade is a part of the floor.
void Shadows::make_faint(const Thinning& thinning) {
    const Graphics::Plain plain = graphics_.plain();
    graphics_.set_blend_factors(1, 6, 1, 6);
    for (const Thinning::Faint& one : thinning.faint()) {
        if (one.much <= 0) break;
        const uint32_t much = static_cast<uint32_t>(std::lround(one.much * 255)) << 24;
        Vertex* const corner = graphics_.quads(1, plain.texture);
        const float left = one.x - one.wide - 1, right = one.x + one.wide + 1, top = one.y - one.deep - 1, bottom = one.y + one.deep + 1;
        corner[0] = {left, top, much, plain.u, plain.v};
        corner[1] = {right, top, much, plain.u, plain.v};
        corner[2] = {right, bottom, much, plain.u, plain.v};
        corner[3] = {left, bottom, much, plain.u, plain.v};
    }
}

// The picture that a window throws on a floor, of the light outside or of that of whoever goes by behind it. What comes from close behind it spreads (Sunlight::near).
// The shader gets places of the window as they were if it did not, because only these change evenly all over the picture. `other`: how strong a light is that shares the
// canvas with that of the openings above it (Lighting::Room::Below)
void Shadows::throw_light(const RoomWindow& window, const Slant& slant, float floor, float other, const Rounds* passing, float daylight) {
    const RoomWindow::Shape& shape = shape_of(window.style);
    const float spread = light_through(window.style).spread;
    // Only from a tall one the light of its top falls much further than that of its foot.
    const bool is_tall = RoomWindow::is_tall(window.style);
    const auto soft_from = [&](double z) { return std::max(0.25f + spread * (static_cast<float>(is_tall ? z : window.middle.z) - floor), 0.6f); };
    const bool jewel = other > 0 && window.style == RoomWindow::kStained;
    const Opening* const opening = opening_of(window.style);
    const float most = jewel ? 4.0f : opening ? 1.5f : soft_from(window.at(0, -shape.tall, 0).z), over = is_tall || jewel ? 1 : kRagged;
    const float half = shape.half * over + most + (opening ? opening->bend.sways : 0), tall = shape.tall * over + most;
    put(graphics_, "Beside", static_cast<float>(window.middle.x + window.middle.y));
    // For what is in its way (window_walls.h) the shader has to know which place of the floor it is at.
    const auto on_floor = [&](double x, double y) {
        const RoomWindow::Way at = window.at(x, y, 0);
        const float fallen = static_cast<float>(at.z) - floor;
        return std::pair{static_cast<float>(at.x) + slant.across * fallen, static_cast<float>(at.y) + slant.down * fallen};
    };
    const auto middle = on_floor(0, 0), along = on_floor(1, 0), below = on_floor(0, 1);
    put(graphics_, "GroundAt", {middle.first, middle.second, floor});
    put(graphics_, "GroundTurn", {along.first - middle.first, along.second - middle.second, below.first - middle.first, below.second - middle.second});
    Vertex* corner = graphics_.quads(1, graphics_.plain().texture);
    const auto add = [&](float x, float y) {
        const float grown = 1 + slant.near * (static_cast<float>(window.at(x, y, 0).z) - floor) / (1 + slant.near * y);
        const RoomWindow::Way at = window.at(static_cast<double>(x * grown), static_cast<double>(y * grown), 0);
        const float fallen = static_cast<float>(at.z) - floor, across = static_cast<float>(at.x) + slant.across * fallen, down = static_cast<float>(at.y) + slant.down * fallen;
        const uint32_t colour = channel_of(0, fallen / 256) | channel_of(1, passing ? std::max(passing->arrives(across, down, floor), 0.02f) : other) | channel_of(2, daylight) | channel_of(3, soft_from(at.z) / 64);
        *corner++ = {across, down, colour, x * grown, y * grown};
    };
    add(-half, -tall);
    add(half, -tall);
    // The light from the sill spreads further over a lower floor (through_gap).
    const float end = window.style == RoomWindow::kGap ? tall + 0.5f * std::max(-floor, 0.0f) : tall;
    add(half, end);
    add(-half, end);
}

// That light as it falls past all that stands in the room, and below which height it ends on something. The view is as small as kSunPast has it.
void Shadows::draw_past(const Frame& frame) {
    const Rectangle& seen = frame.atlas.above;
    const int width = frame.atlas.light.width / 2;
    FloorPair::each(frame.atlas, [&](bool upper) {
        const int left = upper ? (frame.atlas.floors() - 1) * width : 0;
        graphics_.set_view(seen.left, seen.top, seen.right - seen.left, seen.bottom - seen.top, {left, size_.height, width, past_});
        if (frame.camera.is_around()) graphics_.set_clip(FloorPair::seen(frame.camera, seen, {left, size_.height, width, past_}, 24));
        graphics_.set_shader(shaders_[ShaderSet::kStillInLight]);
        graphics_.set_blend_factors(2, 2, 2, 2);
        rooms_.each([&](const RoomModel& room) { frame.shades.show_past(room, upper); });
        draw_sunlight(frame, upper, true);
    });
    graphics_.set_clip({});
    graphics_.set_shader(-1);
    graphics_.set_blend_factors(5, 6, 2, 6);
}

// Under the lake every bay casts the same pattern of lead and moving weed. Work it out once on each floor that is there, with two pixels
// beyond the glass so that the light fades right away at its edges. The glass stands at the same height over the upper floor in both kinds of hall.
void Shadows::lake_pattern(const Frame& frame) {
    const Lighting::Room* lit = nullptr;
    bool above = false, below = false;
    rooms_.each([&](const RoomModel& room) {
        const Lighting::Room& here = frame.lighting.room(room.index);
        if (!here.sunlight.has_sun() || here.sunlight.rows.empty()) return;
        lit = &here;
        above = above || has_floor(room.relief, true);
        below = below || has_floor(room.relief, false);
    });
    if (!lit) return;
    const RoomWindow::Shape& shape = shape_of(RoomWindow::kLake);
    const float half = shape.half + 2, tall = shape.tall + 2;
    if (!arch_) {
        arch_ = graphics_.add_surface(static_cast<int>(4 * half), static_cast<int>(2 * tall));
        graphics_.set_fleeting(arch_);
    }
    graphics_.set_target(arch_);
    graphics_.set_matrix(Graphics::kWorld, {});
    graphics_.clear(0);
    graphics_.set_blending(false);
    graphics_.set_shader(shaders_[ShaderSet::kLakePatch]);
    Look(graphics_, shaders_, frame).put_sunlight(*lit);
    for (const bool upper : {false, true}) {
        if (upper ? !above : !below) continue;
        const float middle = upper ? 3 * half : half;
        const float fallen = lit->sunlight.panes[0].z - (upper ? 0 : kLowerFloor);
        Vertex* corner = graphics_.quads(1, graphics_.plain().texture);
        for (const auto& [x, y] : {std::pair{-half, -tall}, {half, -tall}, {half, tall}, {-half, tall}}) {
            const float distance = fallen - y, soft = std::max(0.25f + light_through(RoomWindow::kLake).spread * distance, 0.6f);
            *corner++ = {middle + x, tall + y, channel_of(0, distance / 256) | channel_of(3, soft / 64), x, y};
        }
    }
    graphics_.set_shader(-1);
    graphics_.set_blending(true);
    graphics_.reset_target();
}

// Its own share of light in the corners of each bay. The way it falls is the same as in lake_rows.
void Shadows::throw_arch(const RoomWindow& window, const Sunlight& light, bool upper, float day) {
    const bool north = window.side == WallFrame::kNorth;
    const float across = north ? light.across : window.side == WallFrame::kWest ? light.down : -light.down;
    const float down = north ? light.down : light.across;
    const RoomWindow::Shape& shape = shape_of(window.style);
    const float half = shape.half + 2, tall = shape.tall + 2, width = window.pitch / (2 * shape.half + 2);
    const uint32_t colour = channel_of(1, day * (north ? 1.0f : 0.85f)) | 0xff000000u;
    Vertex* corner = graphics_.quads(1, arch_);
    for (const auto& [x, y] : {std::pair{-half, -tall}, {half, -tall}, {half, tall}, {-half, tall}}) {
        const RoomWindow::Way at = window.at(static_cast<double>(x * width), static_cast<double>(y), 0);
        const float fallen = static_cast<float>(at.z) - (upper ? 0 : kLowerFloor);
        const float u = (upper ? 0.75f : 0.25f) + x / (4 * half), v = 0.5f + y / (2 * tall);
        *corner++ = {static_cast<float>(at.x) + across * fallen, static_cast<float>(at.y) + down * fallen, colour, u, v};
    }
}

// What falls in through windows, with their pattern. The better qualities find out for every pixel by themselves. `is_past`: as if nothing stood there
void Shadows::draw_sunlight(const Frame& frame, bool upper, bool is_past) {
    const float floor = upper ? 0 : kLowerFloor;
    bool begun = false;
    rooms_.each([&](const RoomModel& room) {
        const Lighting::Room& here = frame.lighting.room(room.index);
        const Sunlight &light = here.sunlight, &below = here.below.sunlight;
        const Rounds& rounds = frame.lighting.rounds(room.index);
        if ((!light.has_sun() && !rounds.is_there()) || (is_past && here.is_settled)) return;
        // The canvas holds two floors even in a hall with just one. Only the one that is there takes the pattern of the glass.
        if (!light.rows.empty() && !has_floor(room.relief, upper)) return;
        if (!begun) {
            graphics_.set_shader(shaders_[ShaderSet::kSunPatch]);
            graphics_.set_blend_factors(2, 2, 2, 2);
        }
        begun = true;
        if (is_past) frame.shades.put_none();
        else frame.shades.put(room, upper);
        const Look look(graphics_, shaders_, frame);
        if (!light.rows.empty()) {
            // One batch for the whole wall. Only the corners repeat, with a different share of the lake's light.
            graphics_.set_shader(-1);
            for (const RoomWindow& window : room.windows.all) {
                if (window.pitch == 0) continue;
                const float day = frame.lighting.through_glass(room, window);
                if (day > 0) throw_arch(window, light, upper, day);
            }
            graphics_.set_shader(shaders_[ShaderSet::kSunPatch]);
        } else {
            look.put_sunlight(here);
            for (int i = 0; i < light.count; i++) {
                const Sunlight::Pane& pane = light.panes[i];
                look.put_watcher(room.index, pane.window);
                if (pane.daylight > 0) throw_light(pane.window, {light.across, light.down, light.near}, floor, 0, nullptr, pane.daylight);
            }
        }
        // That of whoever goes by behind the openings is the same for each of them, only that he is not in their middle.
        for (int i = 0; rounds.is_there() && i < Rounds::kMost && rounds.row[i] > Rounds::kNone; i++) {
            const RoomWindow window = rounds.opening(i);
            const Slant slant{(rounds.row[i] - rounds.x) / rounds.above, rounds.behind / rounds.above, 1 / rounds.above};
            put(graphics_, "SunFall", {slant.across, slant.down, slant.near, 0});
            throw_light(window, slant, floor, 0, &rounds);
        }
        if (!below.has_sun()) return;
        const bool stained = !light.rows.empty() && below.style == RoomWindow::kStained;
        if (stained) {
            graphics_.set_shader(shaders_[ShaderSet::kJewelPatch]);
            graphics_.set_colour_writes(false, true, true, false);
            graphics_.set_blend_factors(2, 6, 1, 2);
        }
        look.put_sunlight(here.light_below());
        for (int i = 0; i < below.count; i++) {
            if (below.panes[i].daylight < 0.02f) continue;
            throw_light(below.panes[i].window, {below.panes[i].window.side == WallFrame::kEast ? -below.across : below.across, below.down, 0}, floor, here.below.cold(here.sun) * below.panes[i].daylight);
        }
        if (stained) {
            graphics_.set_shader(shaders_[ShaderSet::kSunPatch]);
            graphics_.set_colour_writes(true, true, true, true);
            graphics_.set_blend_factors(2, 2, 2, 2);
        }
    });
    if (begun) graphics_.set_shader(-1);
}

// Those of a tree that stands beside an opening of the ruins
void Shadows::draw_leaves(const Frame& frame, bool upper) {
    rooms_.each([&](const RoomModel& room) {
        const Sunlight& light = frame.lighting.room(room.index).sunlight;
        for (int i = 0; i < light.count; i++) leaves_.draw(leaf_field_of(light, light.panes[i].window, upper ? 0 : static_cast<float>(kLowerFloor)), frame.time);
    });
}

// Below the shadows: four pictures of what keeps the light of the lamps from a place, side by side, then two of what the floors throw back, and beside these four of what
// comes back from everything (returned_light.h).
void Shadows::add_walls(const Frame& frame) {
    const float wide = static_cast<float>(size_.width) / 2, top = static_cast<float>(size_.height), middle = top + static_cast<float>(kept_), bottom = middle + static_cast<float>(thrown_rows_);
    graphics_.set_view(0, 0, static_cast<float>(size_.width), static_cast<float>(size_.height + below_), {0, 0, size_.width, size_.height + below_});
    graphics_.set_blending(false);
    if (!has_walls_) {
        Vertex* const corner = graphics_.quads(1, graphics_.plain().texture);
        const float u = graphics_.plain().u, v = graphics_.plain().v;
        constexpr uint32_t kNothing = 0xff000000;
        corner[0] = {0, middle, kNothing, u, v};
        corner[1] = {2 * wide, middle, kNothing, u, v};
        corner[2] = {2 * wide, bottom, kNothing, u, v};
        corner[3] = {0, bottom, kNothing, u, v};
    }
    const Rectangle& seen = frame.atlas.above;
    for (int i = 0; i < (has_walls_ ? 4 : 0); i++) {
        const int quarter = size_.width / 4;
        if (frame.camera.is_around()) {
            constexpr float kMore = 24;
            if (!rooms_.has_floor(i % 2 != 0)) continue;
            graphics_.set_clip(FloorPair::seen(frame.camera, seen, {i * quarter, size_.height, quarter, kept_}, kMore));
        }
        graphics_.set_view(seen.left, seen.top, seen.right - seen.left, seen.bottom - seen.top, {i * quarter, size_.height, quarter, kept_});
        lamps_.show(i % 2 != 0, i > 1, seen, frame.lighting.lamps());
    }
    graphics_.set_clip({});
    // Of all that is in the way of the same lamp, what gets up highest counts.
    if (fires_.has_any() || lamps_.roaming().has_any()) {
        graphics_.set_blending(true);
        graphics_.set_blend_most();
        const Area all{0, size_.height, size_.width, kept_};
        const float across = static_cast<float>(size_.width), down = static_cast<float>(kept_);
        graphics_.set_view(0, 0, across, down, all);
        if (fires_.has_any()) put_part(graphics_, fires_.canvas(), {0, 0, across, down}, {0, 0, 1, 1});
        lamps_.roaming().draw(seen, all);
        graphics_.set_blend_factors(5, 6, 2, 6);
        graphics_.set_blending(false);
    }
    graphics_.set_view(0, 0, static_cast<float>(size_.width), static_cast<float>(size_.height + below_), {0, 0, size_.width, size_.height + below_});
    for (int i = 0; i < (has_walls_ ? 2 : 0); i++) {
        const float left = static_cast<float>(i) * wide / 4;
        thrown_.show(i == 1, frame.atlas.above, {left, middle, left + wide / 4, bottom});
    }
    for (int i = 0; i < (has_walls_ ? LightNet::kFaces : 0); i++) {
        const float left = static_cast<float>(i + 2) * wide / 4;
        frame.returned.show(static_cast<LightNet::Face>(i), frame.atlas.above, {left, middle, left + wide / 4, bottom});
    }
    graphics_.set_blending(true);
}

// The lighter qualities show the prints of feet only in snow, as places where it is darker: a sole and a heel.
void Shadows::mark(const Prints& prints, double size) {
    constexpr struct {
        double ahead, half, along, dark;
    } kParts[] = {{1.4, 2.0, 3.1, 0.52}, {-3.1, 1.6, 1.6, 0.46}};
    if (prints.count() == 0) return;
    graphics_.set_shader(shaders_[ShaderSet::kMark]);
    graphics_.set_blend_factors(2, 4, 2, 6);  // as shadows over each other
    Vertex* corner = graphics_.quads(prints.count() * 2, graphics_.plain().texture);
    for (int i = 0; i < prints.count(); i++) {
        const Prints::Print print = prints.at(i);
        for (const auto& part : kParts) {
            const uint32_t colour = channel_of(0, static_cast<float>(part.dark * print.deep)) | channel_of(1, 0.55f) | 0xff0000u | channel_of(3, 0.55f);
            for (const auto& [side, end] : {std::pair(-1, -1), {1, -1}, {1, 1}, {-1, 1}}) {
                const double beside = side * part.half * size, ahead = (part.ahead + end * part.along) * size;
                *corner++ = {static_cast<float>(print.x + print.across * ahead - print.down * beside), static_cast<float>(print.y + print.across * beside + print.down * ahead), colour,
                             static_cast<float>(side), static_cast<float>(end)};
            }
        }
    }
    graphics_.set_shader(-1);
    graphics_.set_blend_factors(5, 6, 2, 6);
}

// At the bottom, for the upper floor: the prints of feet, each so much of what it is in mud. Without any the ground there is level, if somebody asks.
void Shadows::press(const Frame& frame, const AllPrints& all, double size) {
    constexpr double kSide = 4, kAhead = 6;  // half of what a print needs
    constexpr float kSoft = 0.11f;            // its edge, as a part of its half width
    constexpr double kFades = 24;             // so many pixels before the end of what is there it begins to be gone
    bool is_soft = frame.lighting.rain();
    rooms_.each([&](const RoomModel& room) { is_soft = is_soft || room.keeps() > 0; });
    if (!is_soft) return;
    const int rows = std::min(below_, prints_);
    const Part there = printed(frame);
    graphics_.set_view(there.left, there.top, there.width, there.height, {0, size_.height + below_ - rows, size_.width, rows});
    graphics_.clear(0xff008080);
    int count = 0;
    for (const Prints& prints : all) count += prints.count();
    if (count == 0 || rows < prints_) return;
    graphics_.set_shader(shaders_[ShaderSet::kPrint]);
    put(graphics_, "Soft", frame.camera.is_around() ? kSoft : 0);
    graphics_.set_blend_factors(9, 3, 1, 6);  // what is one half changes nothing
    Vertex* corner = graphics_.quads(count, graphics_.plain().texture);
    const auto byte_of = [](double part) { return static_cast<uint32_t>(std::lround(std::clamp(part, 0.0, 1.0) * 255)); };
    for (const Prints& prints : all) for (int i = 0; i < prints.count(); i++) {
        const Prints::Print print = prints.at(i);
        const double inside = std::min({print.x - there.left, there.left + there.width - print.x, print.y - there.top, there.top + there.height - print.y});
        const double deep = frame.camera.is_around() ? print.deep * std::clamp((inside - 8) / kFades, 0.0, 1.0) : print.deep;
        const uint32_t colour = byte_of(deep) | byte_of(print.water) << 8 | byte_of(print.across * 0.5 + 0.5) << 16 | byte_of(print.down * 0.5 + 0.5) << 24;
        for (const auto& [side, end] : {std::pair(-1, -1), {1, -1}, {1, 1}, {-1, 1}}) {
            const double u_there = side * kSide, v_there = end * kAhead;
            *corner++ = {static_cast<float>(print.x + (print.across * v_there - print.down * u_there) * size), static_cast<float>(print.y + (print.across * u_there + print.down * v_there) * size),
                         colour, static_cast<float>(u_there), static_cast<float>(v_there)};
        }
    }
    graphics_.set_shader(-1);
    graphics_.set_blend_factors(5, 6, 2, 6);
}

}  // namespace beyond
