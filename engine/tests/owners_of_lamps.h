// Whether the shadows of lamps are where they have to be, in a picture of the real game (view_owners.cpp). What moves throws them into a canvas of its own (view/fire_shadows.h). For
// what stands still in the light of a lamp that goes about, the graphics chip finds them on that of all shadows (view/roaming_shade.h).
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "draw/graphics.h"
#include "system_checks.h"
#include "view/hd_view.h"
#include "view/stage.h"

namespace beyond {

inline std::string at(double x, double y) { return " at " + std::to_string(std::lround(x)) + ", " + std::to_string(std::lround(y)); }

// What a shadow or a mark may come from: where it touches the floor, half of its size there, its height, and a place right before its foot.
struct Owner {
    double x = 0, y = 0, wide = 0, deep = 0, tall = 0, before_x = 0, before_y = 0;
    bool lower = false, upper = false, casts = false;
    double mark_x = 0, mark_y = 0, mark_half = 0, mark_deep = 0;
};

struct LampFindings {
    int thrown = 0, strange = 0, unlit = 0, rays = 0, wrong_rays = 0, lights = 0, astray = 0, deep = 0, feet = 0, own = 0, rooms = 0, lit = 0, doors = 0, shut = 0;
    std::string where_strange, where_unlit, where_rays, where_astray, where_own, where_shut;

    template <typename Name>
    void look_at_movers(const HdView::Parts& parts, Graphics& graphics, const std::vector<Owner>& bodies, const std::string& there, const Name& name_of);
    void look_at_rooms(const HdView::Parts& parts, Graphics& graphics, const std::string& there);
    void look_at_walls(const HdView::Parts& parts, const std::string& there);
    void look_at_doors(const HdView::Parts& parts, Graphics& graphics, const std::string& there);
    void look_along(const RoomModel& model, const WallFrame& frame, const Lamp& lamp, const std::string& there);
    void tell() const;
};

// Whether a place lies behind a body as seen from a lamp, and no further than its shadow may go. A flame is no point, so further away there is more beside it.
inline bool is_behind(double x, double y, const Lamp& lamp, const Owner& body) {
    constexpr double kRound = 6.283185307, kBeside = 0.052, kFlame = 2.5, kLongest = 2.5;  // three degrees
    const double from_x = static_cast<double>(lamp.x), from_y = static_cast<double>(lamp.y);
    const double far = std::hypot(body.x - from_x, body.y - from_y), way = std::max(std::hypot(x - from_x, y - from_y), 1.0), half = std::hypot(body.wide, body.deep);
    if (far <= half + 1) return true;  // it stands around it
    const double turned = std::fabs(std::remainder(std::atan2(y - from_y, x - from_x) - std::atan2(body.y - from_y, body.x - from_x), kRound));
    const double soft = (3 + kFlame * std::max(way / far - 1, 0.0)) / way;
    return turned <= std::asin(half / far) + soft + kBeside && way >= far - half - 3 && way <= far + half + kLongest * body.tall + 6;
}

// A window can drown out a lamp even when the lamp alone would be bright enough.
// Sample the owner's width at three heights, as FireShadows does, independently of
// the canvas we are checking. Only the direct light counts for this comparison.
inline float shadow_in_daylight(const HdView::Parts& parts, const Owner& body, float floor, int lamp) {
    const auto& room = parts.lighting.room_at(body.x, body.y);
    if (room.is_settled || room.sunlight.count + room.below.sunlight.count == 0) return 1;
    const auto brightness = [](const Colour& c) { return 0.30f * c.red + 0.59f * c.green + 0.11f * c.blue; };
    const float x = static_cast<float>(body.x), y = static_cast<float>(body.y);
    constexpr float kGlass = 0.85f;  // transmission through the middle of a pane
    float part = 0, light = 0;
    for (const float up : {0.1f, 0.4f, 0.7f}) {
        const float high = up * static_cast<float>(body.tall);
        const float weight = parts.scene.shades().comes_in(body.x, body.y, floor == kLowerFloor, high) / (9 * kGlass);
        for (const float side : {-0.7f, 0.0f, 0.7f}) {
            const float across = x + side * static_cast<float>(body.wide);
            const float above = room.sunlight.through(across, y, floor + high);
            const float below = room.below.sunlight.through(across, y, floor + high);
            const float a = above * brightness(room.sun), b = below * brightness(room.below.sun);
            part += weight * (a >= b ? above : below);
            light += weight * std::max(a, b);
        }
    }
    if (part <= 0) return 1;
    part = std::min(part, 1.0f);
    const FireShadows::Around direct{brightness(room.mood.ambient), brightness(room.mood.key) * room.main.from[2], room.open, 0, 0, {}};
    float shares[Lamps::kMost];
    const auto here = FireShadows::find_shares(parts.lighting.lamps(), direct, x, y, floor, shares);
    return left_by_day(shares[lamp], here.light, part, light / part);
}

// Every lamp has a channel of its own for what it throws behind who moves.
template <typename Name>
void LampFindings::look_at_movers(const HdView::Parts& parts, Graphics& graphics, const std::vector<Owner>& bodies, const std::string& there, const Name& name_of) {
    const FireShadows& fires = parts.scene.shadows().fire_shadows();
    const int canvas = fires.canvas(), width = graphics.width(canvas), height = graphics.height(canvas), wide = width / 4;
    if (parts.lighting.rain() || !fires.has_any() || width <= 0 || height <= 0) return;
    std::vector<uint8_t> pixels(static_cast<size_t>(width) * static_cast<size_t>(height) * 4);
    graphics.read(canvas, {0, 0, width, height}, pixels.data());
    const double left = static_cast<double>(parts.scene.atlas.above.left), top = static_cast<double>(parts.scene.atlas.above.top);
    for (int number = 0; number < Lamps::kMost; number++) {
        const Lamp& lamp = parts.lighting.lamps().at(number);
        if (lamp.sum() <= 0 || lamp.broad) continue;
        const int dark = lamp.unseen ? 38 : 77;  // three pixels high, and half as much of it in a light from nowhere
        // Nothing that is the player's does in the light of the lamp that he wears.
        const auto throws = [&](const Owner& body) { return body.casts && !parts.stands[static_cast<size_t>(&body - bodies.data())].is_his(lamp.worn); };
        for (const bool upper : {false, true}) {
            const auto dark_at = [&](int column, int row) -> int {
                if (column < 0 || row < 0 || column >= wide || row >= height) return 0;
                return pixels[(static_cast<size_t>(row) * static_cast<size_t>(width) + static_cast<size_t>((number / 4 * 2 + (upper ? 1 : 0)) * wide + column)) * 4 + static_cast<size_t>(number % 4)];
            };
            for (int row = 0; row < height; row++) {
                for (int column = 0; column < wide; column++) {
                    if (dark_at(column, row) < dark) continue;
                    thrown++;
                    const double x = left + (column + 0.5) * FireShadows::kCoarse, y = top + (row + 0.5) * FireShadows::kCoarse;
                    if (std::any_of(bodies.begin(), bodies.end(), [&](const Owner& body) { return throws(body) && (upper ? body.upper : body.lower) && is_behind(x, y, lamp, body); })) continue;
                    strange++;
                    where_strange = there + at(x, y) + ", of the lamp" + at(static_cast<double>(lamp.x), static_cast<double>(lamp.y));
                    if (std::getenv("TELL")) printf("strange: %s, %d\n", where_strange.c_str(), dark_at(column, row));
                }
            }
            for (size_t i = 0; i < bodies.size(); i++) {
                const Owner& body = bodies[i];
                const Stand& stand = parts.stands[i];
                const float floor = upper ? 0 : kLowerFloor;
                if (!throws(body) || !(upper ? body.upper : body.lower) || body.tall < 8 || stand.touch.air > 0.5 || (!stand.form && stand.figure.seen < 0.99f)) continue;
                if (lamp.z < floor + 2) continue;  // It hangs at the wall of the lower floor, and from below nothing gets on this one.
                const Lamp::Arrival light = lamp.arrive(static_cast<float>(body.x), static_cast<float>(body.y), floor);
                const double across = body.x - static_cast<double>(lamp.x), down = body.y - static_cast<double>(lamp.y), far = std::hypot(across, down), half = std::max(body.wide, body.deep);
                if (light.part * (0.30f * lamp.colour.red + 0.59f * lamp.colour.green + 0.11f * lamp.colour.blue) < 0.1f || far < half + 14) continue;
                if (static_cast<double>(parts.lighting.shown_at(body.x, body.y)) < 0.5) continue;  // the dark hides it
                // Follow the ray through the centre to the far face of a box. A table may be much wider than it is deep,
                // so stepping by its half width behind the centre can put the whole sample beyond the light.
                double edge = half;
                if (stand.form && !parts.scene.bodies().hull(stand).is_round && body.wide > 0 && body.deep > 0) {
                    edge = far / std::max(std::fabs(across) / body.wide, std::fabs(down) / body.deep);
                }
                const int column = static_cast<int>((body.x + across / far * (edge + 2) - left) / FireShadows::kCoarse);
                const int row = static_cast<int>((body.y + down / far * (edge + 2) - top) / FireShadows::kCoarse);
                if (column < 6 || row < 6 || column >= wide - 6 || row >= height - 6) continue;
                int darkest = 0;
                for (int y = -4; y <= 4; y++) {
                    for (int x = -4; x <= 4; x++) darkest = std::max(darkest, dark_at(column + x, row + y));
                }
                if (darkest >= dark) continue;
                const int needed = static_cast<int>(std::lround(static_cast<float>(dark) * shadow_in_daylight(parts, body, floor, number)));
                if (darkest >= needed) {
                    if (std::getenv("TELL")) printf("in daylight: %s in %s%s, got %d, needed %d\n", name_of(stand).c_str(), there.c_str(), at(body.x, body.y).c_str(), darkest, needed);
                    continue;
                }
                unlit++;
                where_unlit = name_of(stand) + " in " + there + at(body.x, body.y) + ", of the lamp" + at(static_cast<double>(lamp.x), static_cast<double>(lamp.y));
                if (std::getenv("TELL")) printf("unlit: %s, %.1f over that floor, %d of %d\n", where_unlit.c_str(), static_cast<double>(lamp.z - floor), darkest, needed);
            }
        }
    }
}

// What everything that stands still keeps from a lamp that goes about (roaming_shade.h): the canvas beside slow rays from all of its flame. Only places where these agree are looked at.
inline void LampFindings::look_at_rooms(const HdView::Parts& parts, Graphics& graphics, const std::string& there) {
    const RoomModel* const model = parts.rooms.current();
    if (!model || !model->relief.walls || parts.lighting.rain()) return;
    constexpr int kWide = Atlas::kWidth / 2, kHigh = Atlas::kHeight / 2, kEachPlace = 3, kFlame = 4;
    constexpr double kBegins = 5, kOwn = 2.5, kStep = 0.5, kFalls = 0.4, kEndless = 32, kClose = 5, kDoorway = 30;  // as there
    const Rectangle& seen = parts.scene.atlas.above;
    std::vector<uint8_t> pixels, moving;
    for (int which = 0; which < 2 * Lamps::kMost; which++) {
        const int number = which / 2;
        const bool upper = which % 2 == 1;
        const Lamp& lamp = parts.lighting.lamps().at(number);
        if (lamp.sum() < 0.1f || lamp.broad || lamp.fixed || parts.rooms.room_at(lamp.x, lamp.y) != model) continue;
        HeightMap heights = upper ? model->heights.upper : model->heights.lower;
        heights.rises = heights.for_lamps();  // they shine between the bars of a cell
        heights.through.clear();
        const double from_x = static_cast<double>(lamp.x), from_y = static_cast<double>(lamp.y), high = static_cast<double>(lamp.z - (upper ? 0 : kLowerFloor)), reach = static_cast<double>(lamp.wide()) - 6;
        if (heights.rises.empty() || !heights.under.empty() || high <= 4) continue;
        bool is_free = true;  // or it stands before a wall instead
        for (int down = -8; down <= 8; down++) {
            for (int across = -8; across <= 8; across++) is_free = is_free && static_cast<double>(heights.at(from_x + across, from_y + down)) < high - 1;
        }
        // One that comes in through a door, or is deep in something, only has things in its way.
        float out_x = lamp.x, out_y = lamp.y;
        come_out(out_x, out_y, [&](float x, float y) { return heights.at(static_cast<double>(x), static_cast<double>(y)) - static_cast<float>(high); });
        const bool is_deep = lamp.enters || static_cast<double>(heights.at(static_cast<double>(out_x), static_cast<double>(out_y))) > high;
        if (!is_free && !is_deep) continue;
        const auto high_at = [&](double x, double y) { return is_deep && !heights.has_scenery(x, y) ? 0.0 : static_cast<double>(heights.at(x, y)); };
        if (pixels.empty()) {
            pixels.resize(static_cast<size_t>(4 * kWide * kHigh) * 4);
            moving.resize(pixels.size());
            graphics.read(parts.scene.shadows().canvas(), {0, Atlas::kHeight, 4 * kWide, kHigh}, pixels.data());
            graphics.read(parts.scene.shadows().fire_shadows().canvas(), {0, 0, 4 * kWide, kHigh}, moving.data());
        }
        int places = 0, wrong = 0;
        std::string last;
        for (int row = 0; row < kHigh; row += kEachPlace) {
            for (int column = 0; column < kWide; column += kEachPlace) {
                const double x = static_cast<double>(seen.left) + 2 * column + 1, y = static_cast<double>(seen.top) + 2 * row + 1, across = x - from_x, down = y - from_y, far = std::hypot(across, down);
                if (far < 12 || far > reach || parts.rooms.room_at(x, y) != model || static_cast<double>(heights.at(x, y)) > 0.5) continue;
                const size_t pixel = (static_cast<size_t>(row) * static_cast<size_t>(4 * kWide) + static_cast<size_t>((number / 4 * 2 + (upper ? 1 : 0)) * kWide + column)) * 4 + static_cast<size_t>(number % 4);
                if (moving[pixel] > 0) continue;
                bool beside = false;  // something, where the canvas is too coarse
                for (int i = 0; i < 9; i++) beside = beside || static_cast<double>(heights.at(x + (i % 3 - 1) * kClose, y + (i / 3 - 1) * kClose)) > 2;
                if (beside) continue;
                double least = 1000, most = 0;
                for (int i = -kFlame; i <= kFlame; i++) {
                    const double begins_x = from_x - down / far * i, begins_y = from_y + across / far * i, along_x = (x - begins_x) / far, along_y = (y - begins_y) / far;
                    double low = 0, top = 0;
                    for (double gone = is_deep ? kDoorway : kBegins; gone < far - kOwn; gone += kStep) {
                        const double there_is = high_at(begins_x + along_x * gone, begins_y + along_y * gone), ray = high + (there_is - high) * far / gone;
                        const auto ends = [&](double endless) { return std::min(ray, there_is < endless ? there_is - kFalls * (far - gone) : 64.0); };
                        low = std::max(low, ends(kEndless + 2));
                        top = std::max(top, ends(kEndless - 2));
                    }
                    least = std::min(least, low);
                    most = std::max(most, top);
                }
                if (most > 0 && least < 8) continue;
                places++;
                if (most > 0 ? pixels[pixel] >= 110 : pixels[pixel] <= 24) continue;
                wrong++;
                last = at(x, y) + (most > 0 ? " should be dark" : " should be light") + " and is " + std::to_string(pixels[pixel]);
            }
        }
        rays += places;
        deep += is_deep && places > 0;
        if (std::getenv("TELL") && is_deep) printf("door: %s%s, %d of %d\n", there.c_str(), at(from_x, from_y).c_str(), wrong, places);
        if (wrong <= 1 + places / (high > 64 ? 12 : 50)) continue;  // From high above it misses the top of what is thin.
        wrong_rays++;
        where_rays = there + ": " + std::to_string(wrong) + " of " + std::to_string(places) + " places around the lamp" + at(from_x, from_y) + ", the last one" + last;
        if (std::getenv("TELL")) printf("rays: %s\n", where_rays.c_str());
    }
}

// Light that a moment sends through a door gets past its frame and onto the floor before it.
inline void LampFindings::look_at_doors(const HdView::Parts& parts, Graphics& graphics, const std::string& there) {
    constexpr double kAlong = 16, kBehind = 17, kLow = 0.5;  // as in Staging::shine_through
    constexpr int kEach = 8, kFurthest = 32;  // pixels before the door
    const RoomModel* const model = parts.rooms.current();
    if (!model || !model->relief.walls) return;
    rooms++;
    bool is_lit = false;
    const ShaderSet none(graphics);
    for (const Door& door : parts.rooms.doors()) {
        WallFrame frame;
        if (parts.rooms.room_at(door.x + 16 - door.across * 24, door.y + 12 - door.down * 24) != model || !parts.rooms.find_frame(door, frame)) continue;
        is_lit = is_lit || (door.lit && !door.secret && door.status == Door::kOpen);  // Behind the others nothing burns.
        const WallFrame::Place foot = frame.at(kAlong, Door::kDeep, 0);
        const bool lower = foot.z < static_cast<double>(kLowerFloor) / 2 - 8;
        const HeightMap& heights = lower ? model->heights.lower : model->heights.upper;
        Stage stage;
        stage.add(1, {static_cast<float>(foot.x + door.across * kBehind), static_cast<float>(foot.y + door.down * kBehind), static_cast<float>(foot.z)}, 20, 136, {1, 1, 1}, 0, Stage::kThroughWalls);
        Lamps lamps;
        lamps.begin(true);
        for (const Stage::Light& light : stage.lights) lamps.add(light.name, light.lamp, 1);
        lamps.choose();
        RoamingShade shade(graphics, none, parts.rooms);
        shade.find(lamps);
        for (int before = 1; before <= kFurthest; before++) {
            const double x = foot.x - door.across * before, y = foot.y - door.down * before;
            if (before >= kEach && static_cast<double>(heights.at(x, y)) > kLow) break;  // It stands before the door.
            if (before % kEach) continue;
            ShadeOfLamps all;
            shade.add(all, x, y, lower);
            doors++;
            if (all.kept(0, 0) < 0.5f) continue;
            shut++;
            where_shut = there + at(foot.x - model->left, foot.y - model->top) + ", " + std::to_string(before) + " before it";
            if (std::getenv("TELL")) printf("shut: %s\n", where_shut.c_str());
        }
        shade.close();
    }
    lit += is_lit;
}

// The light of flames on a wall begins there, or their shadows would point elsewhere, and the wall itself could lie between them and the room.
inline void LampFindings::look_at_walls(const HdView::Parts& parts, const std::string& there) {
    const RoomModel* const model = parts.rooms.current();
    if (!model || !model->relief.walls) return;
    constexpr double kFar = 14;
    const std::vector<Lamp> lamps = parts.lighting.lamps_in(*model);
    for (const Stand& stand : parts.stands) {
        WallFrame frame;
        if (!stand.hung || stand.hung->kind != WallPicture::kLit || parts.rooms.find_hung(*stand.hung, stand.left, stand.top, frame) != model) continue;
        const Vector flames = (WallPicture::flame(frame, 0) + WallPicture::flame(frame, 1)) * 0.5;
        lights++;
        const auto found = std::find_if(lamps.begin(), lamps.end(), [&](const Lamp& lamp) { return lamp.flame && std::hypot(static_cast<double>(lamp.x) - flames.x, static_cast<double>(lamp.y) - flames.y) < kFar; });
        if (found != lamps.end()) {
            look_along(*model, frame, *found, there + at(flames.x - model->left, flames.y - model->top));
            continue;
        }
        astray++;
        where_astray = there + at(flames.x - model->left, flames.y - model->top);
        if (std::getenv("TELL")) printf("astray: %s\n", where_astray.c_str());
    }
}

// And that wall keeps none of it from the floor along its foot. What stands there may, and so may a pillar, a rock or the next wall in a corner.
inline void LampFindings::look_along(const RoomModel& model, const WallFrame& frame, const Lamp& lamp, const std::string& there) {
    constexpr double kFoot = 31, kBefore = 9, kFurthest = 72, kEach = 4, kStep = 0.5, kClose = 9, kAround = 6, kLow = 0.5, kHigher = 12;
    const HeightMap& heights = model.relief.tall ? model.heights.lower : model.heights.upper;
    const double high = static_cast<double>(lamp.z - (model.relief.tall ? kLowerFloor : 0));
    if (heights.rises.empty()) return;
    float x = lamp.x, y = lamp.y;
    come_out(x, y, [&](float there_x, float there_y) { return heights.at(static_cast<double>(there_x), static_cast<double>(there_y)) - static_cast<float>(high); });
    FireRays from;
    const FireShade fine = from.shine(heights, lamp.x, lamp.y, static_cast<float>(high), lamp.wide(), 2), coarse = from.shine(heights, lamp.x, lamp.y, static_cast<float>(high), lamp.wide(), 4);  // in the lighter qualities
    const WallFrame::Place out = frame.way(0, 0, 1), middle = frame.at(frame.wide() / 2, kFoot, 0);
    const double flat = std::max(std::hypot(out.x, out.y), 0.01), out_x = out.x / flat, out_y = out.y / flat, from_x = static_cast<double>(x), from_y = static_cast<double>(y);
    // Something that is much higher than this wall is below the lamp, as far behind its foot, is not this wall.
    const auto is_other = [&](double at_x, double at_y) {
        const double before = (at_x - middle.x) * out_x + (at_y - middle.y) * out_y;
        return heights.has_scenery(at_x, at_y) || static_cast<double>(heights.at(at_x, at_y)) > static_cast<double>(heights.at(middle.x + out_x * before, middle.y + out_y * before)) + kHigher;
    };
    int places = 0, dark = 0;
    std::string last;
    for (double aside = -kFurthest; aside <= kFurthest; aside += kEach) {
        if (!frame.is_wall(frame.wide() / 2 + aside, kFoot)) continue;
        const WallFrame::Place foot = frame.at(frame.wide() / 2 + aside, kFoot, 0);
        const double to_x = foot.x + out_x * kBefore, to_y = foot.y + out_y * kBefore, far = std::hypot(to_x - from_x, to_y - from_y), along_x = (to_x - from_x) / far, along_y = (to_y - from_y) / far;
        bool is_free = static_cast<double>(heights.at(to_x, to_y)) < kLow;
        for (double gone = kClose; gone < far + kAround && is_free; gone += kStep) {
            for (double beside = -kAround; beside <= kAround; beside += 2) is_free = is_free && !is_other(from_x + along_x * gone - along_y * beside, from_y + along_y * gone + along_x * beside);
        }
        if (!is_free) continue;
        places++;
        if (std::max(fine.until(to_x, to_y), coarse.until(to_x, to_y)) < 2) continue;
        dark++;
        last = at(to_x - model.left, to_y - model.top) + " up to " + std::to_string(fine.until(to_x, to_y)) + ", or " + std::to_string(coarse.until(to_x, to_y)) + " in the lighter qualities";
    }
    feet += places;
    if (std::getenv("TELL")) printf("wall %d: %s, %d of %d%s\n", static_cast<int>(frame.side()), there.c_str(), dark, places, last.c_str());
    if (dark * 10 <= places) return;  // the end of the next wall
    own++;
    where_own = there + ": " + std::to_string(dark) + " of " + std::to_string(places) + " places, the last one" + last;
}

inline void LampFindings::tell() const {
    check(astray == 0, std::to_string(astray) + " of " + std::to_string(lights) + " lights on walls have no lamp at their flames, the last one in " + where_astray);
    check(own == 0, std::to_string(own) + " lights on walls do not reach the floor along their own wall, the last one in " + where_own);
    check(strange == 0, std::to_string(strange) + " places are dark in the light of a lamp without anybody before it, the last one in " + where_strange);
    check(unlit == 0, std::to_string(unlit) + " times somebody threw no shadow in the light of a lamp, the last one was " + where_unlit);
    check(wrong_rays == 0, std::to_string(wrong_rays) + " times a lamp that goes about has other shadows than slow rays say, the last time in " + where_rays);
    check(shut == 0, std::to_string(shut) + " of " + std::to_string(doors) + " places before doors have no light that comes through there, the last one in " + where_shut);
    // Whoever finds nothing wrong has to have looked at something. The few lights in houses have their furniture before them.
    printf("In %d rooms with walls: %d lights on these and %d places along them, %d with a door into light, which came through %d times, %d places before doors, %d places around lamps that go about, %d behind who moves.\n", rooms, lights, feet, lit, deep, doors, rays, thrown);
    check((lights < 10 || feet >= lights) && 2 * deep >= lit && doors >= rooms && rays >= 100 * rooms && thrown >= 100 * rooms, "that is enough to tell whether they are right");
}

}  // namespace beyond
