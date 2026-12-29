// How dark the shadows of lamps are, on something level that a shader of the view draws (view_shaders.cpp). Each takes the light of its own lamp and leaves that of all others. So
// one sees two between two lamps, each in the colour of the other one, and it is darkest where they cross, but never black. FireShadows::find_shares works out the same without a
// shader, for the lighter qualities.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <iterator>
#include <string>
#include <vector>

#include "draw/graphics.h"
#include "system_checks.h"
#include "view/fire_shade.h"
#include "view/fire_shadows.h"
#include "view/height_map.h"
#include "view/matter.h"
#include "view/modeller.h"
#include "view/shader_set.h"
#include "view/shader_tools.h"
#include "view/sunlight.h"

namespace beyond {

inline void test_shares(Graphics& graphics, Quality quality) {
    if (!is_full(quality)) return;
    constexpr int kSide = 4, kRows = 40;
    constexpr float kLow = 0.05f, kBelow = 304.0f / 1140;  // a row of the canvas for the main light, and where on it begins what lamps lack
    ShaderSet shaders(graphics);
    shaders.choose(quality);
    Pixels canvas, skin;
    canvas.width = canvas.height = skin.width = skin.height = 1;
    canvas.rgba = {150, 150, 150, 255};
    skin.rgba = {132, 130, 132, 128};
    const int texture = graphics.add_texture(canvas), target = graphics.add_surface(kSide, kSide), structure = graphics.add_texture(skin);
    std::vector<Corner> corners;
    for (const auto& [x, y] : {std::pair{-1, -1}, {1, -1}, {1, 1}, {-1, 1}}) {
        corners.push_back({static_cast<float>(x), static_cast<float>(y), 0, 0x00ff8080 | static_cast<uint32_t>(Matter::kStone) << 24, 0.5f, 0.5f + static_cast<float>(Modeller::kPlain)});
    }
    const int mesh = graphics.add_mesh(corners.data(), 1);
    float shining[2 * Matter::kKinds];
    for (int i = 0; i < 2 * Matter::kKinds; i++) shining[i] = static_cast<float>(i % 2);  // it does not shine
    Lamps lamps;
    lamps.begin(true);
    const auto add = [&](int name, float x, const Colour& colour) {
        Lamp lamp;
        lamp.x = x;
        lamp.z = 40;  // so high that something level has nearly all of it
        lamp.reach = 100;
        lamp.colour = colour;
        lamp.fixed = lamp.flame = true;
        lamps.add(name, lamp, static_cast<float>(10 - name));
    };
    add(0, -20, {0.9f, 0.35f, 0.15f});
    add(1, 20, {0.2f, 0.4f, 0.9f});
    lamps.choose();
    struct Seen {
        int red = 0, green = 0, blue = 0;
        int all() const { return red + green + blue; }
    };
    const std::string name = "in quality " + std::to_string(static_cast<int>(quality) + 1);
    for (const float open : {1.0f, 0.0f}) {
        const FireShadows::Around room{open > 0 ? 0.45f : 0.30f, open > 0 ? 0.2f : 0.05f, open, 0.35f + 0.35f * open, 0.5f * open};
        // `first` and `second` say whether something stands before these lamps. Without them the light of the room gets as much weaker instead. Things hide both from so much of
        // the floor (LampShade::Fallen), and so much of their light gets around these.
        // And a window may be near: so bright is its light, and so far beside the middle of that lies this place.
        struct Window {
            float sun = 0, aside = 0;
            bool in_house = false, behind_wall = false;
        };
        const auto draw = [&](bool first, bool second, bool lit = true, float part = 1, float hides = 0, float spills = 0, const Window& window = {}, float strong = 1) {
            Pixels dark;
            dark.width = 1;
            dark.height = kRows;
            const auto until = [](bool covered) { return static_cast<uint8_t>(covered ? FireShade::coded(FireShade::kHighest) * 255 : 0); };
            for (int row = 0; row < kRows; row++) {
                const bool below = static_cast<float>(row) > kBelow * kRows - 2;
                dark.rgba.insert(dark.rgba.end(), {below ? until(first) : uint8_t{0}, below ? until(second) : uint8_t{0}, 0, 0});
            }
            const int shadow = graphics.add_texture(dark);
            float places[4 * Lamps::kMost] = {}, colours[4 * Lamps::kMost] = {};
            for (int i = 0; lit && i < 2; i++) {
                const Lamp& lamp = lamps.at(i);
                const float place[4] = {lamp.x, lamp.y, lamp.z, 1 / lamp.reach}, colour[4] = {lamp.colour.red * strong, lamp.colour.green * strong, lamp.colour.blue * strong, 2};
                std::copy_n(place, 4, places + 4 * i);
                std::copy_n(colour, 4, colours + 4 * i);
            }
            const float everywhere = room.everywhere * part, main = room.main * part;
            graphics.set_target(target);
            graphics.clear(0);
            graphics.set_view(-1, -1, 2, 2, {0, 0, kSide, kSide});
            graphics.set_shader(shaders[ShaderSet::kBody]);
            put(graphics, "Canvas", {1, 1, 1, 1});
            put(graphics, "Ambient", {everywhere, everywhere, everywhere});
            put(graphics, "Key", {main, main, main});
            put(graphics, "KeyFrom", {0, 0, 1});
            put(graphics, "Pool", {0, 1});  // which is everywhere
            put(graphics, "EyeAt", {0, 100, 200});
            put(graphics, "Strength", {1, 0, 0.08f + 0.92f * open});
            put(graphics, "Everywhere", {1, 1, 1});  // The game shows all of the place, in a dark room as well.
            put(graphics, "FromFires", {lit ? room.from_fires : 0, lit ? room.main_from_fires : 0});
            put(graphics, "Pane", {static_cast<float>(RoomWindow::kLattice), 9, 11, window.sun > 0 ? 1.0f : 0.0f});
            const float middle[4 * Sunlight::kMost] = {5 + window.aside, 3, 40, 0}, turn[4 * Sunlight::kMost] = {1, 0, 0, 1};
            put(graphics, "PaneAt", middle);
            put(graphics, "PaneTurn", turn);
            put(graphics, "Sun", {window.sun, window.sun, window.sun});
            put(graphics, "SunWay", {0, 0, 1});
            put(graphics, "Falling", {0, 0, 0.02f, 0});
            put(graphics, "ThrownAround", window.in_house ? 0.0f : 1.0f);
            put(graphics, "Settled", window.in_house ? 1.0f : 0.0f);
            float solids[5 * Sunlight::kWalls] = {};
            std::fill_n(solids + 4 * Sunlight::kWalls, Sunlight::kWalls, -1000.0f);
            if (window.behind_wall) {
                const float edges[5] = {-10, -2, -10, -2, 40};  // where it begins and ends across and down, and how high it is
                for (int i = 0; i < 5; i++) std::fill_n(solids + i * Sunlight::kWalls, Sunlight::kWalls, edges[i]);
            }
            put(graphics, "Solids", solids);
            put(graphics, "SunFall", {window.behind_wall ? 0.5f : 0.0f, window.behind_wall ? 0.5f : 0.0f, 0, 0});
            put(graphics, "LampAt", places);
            put(graphics, "LampColour", colours);
            const float hidden[Lamps::kMost] = {hides, hides}, around[Lamps::kMost] = {spills, spills};
            put(graphics, "Beside", hidden);
            put(graphics, "Hides", hidden);
            put(graphics, "Spills", around);
            put(graphics, "Fall", {1, 1});
            put(graphics, "OnFloor", {0, kLow, 0, 0});
            put(graphics, "KeptHere", 1.0f);
            put(graphics, "Shining", shining);
            put_texture(graphics, "Shadow", shadow, 0);
            put_texture(graphics, "Structure", structure, Graphics::kFiltered);
            graphics.draw_mesh(mesh, 0, 1, texture);
            graphics.set_shader(-1);
            graphics.reset_target();
            uint8_t pixel[4];
            graphics.read(target, {kSide / 2, kSide / 2, 1, 1}, pixel);
            graphics.remove_texture(shadow);
            return Seen{pixel[0], pixel[1], pixel[2]};
        };
        const Seen whole = draw(false, false), one = draw(true, false), other = draw(false, true), both = draw(true, true);
        const std::string where = name + (open > 0 ? " in a lit room " : " in a dark room ");
        const auto told = [](const Seen& seen) { return std::to_string(seen.red) + "/" + std::to_string(seen.green) + "/" + std::to_string(seen.blue); };
        check(one.all() * 100 < whole.all() * 85 && other.all() * 100 < whole.all() * 85, where + "one sees the shadow of each of two lamps: " + told(one) + " and " + told(other) + " of " + told(whole));
        // These two lamps are nearly all the light there is. In a lit room each of them alone already leaves only half of it, and that is close to where it ends.
        check(both.all() * 100 < std::min(one.all(), other.all()) * (open > 0 ? 95 : 85) && both.all() > 12, where + "it is darkest where they cross, and not black: " + told(both));
        check(open <= 0 || both.all() * 100 > whole.all() * 40, where + "nearly half of all light is left even there: " + told(both));
        check(one.blue * whole.red > one.red * whole.blue && other.red * whole.blue > other.blue * whole.red, where + "each has the colour of the other lamp");
        // What a counter hides from a fire at all times is no shadow but how light it is there, and beside it no lighter than the floor would be without it.
        for (const float hides : {0.1f, 0.6f}) {
            const Seen there = draw(true, true, true, 1, hides), beside = draw(false, false, true, 1, hides);
            const float gets = static_cast<float>(there.all()) / static_cast<float>(both.all()), more = static_cast<float>(beside.all()) / static_cast<float>(whole.all());
            const std::string some = where + "where things hide the fires from " + std::to_string(hides) + " of the floor ";
            if (hides < 0.2f) check(gets < 1.15f && there.all() * 100 < beside.all() * 75, some + "their shadows are as dark as beside one that is alone: " + told(there) + " and " + told(both));
            else check(gets >= (open > 0 ? 1.0f : 0.85f) && there.all() < beside.all(), some + "it is about as dark as without them: " + told(there) + " and " + told(both));
            check(more >= 1 && more < 1.15f, some + "it gets little lighter beside that: " + std::to_string(more));
        }
        const Seen way = draw(true, true, true, 1, 0.7f, 0.8f), without = draw(true, true, true, 1, 0.7f);
        check(way.all() * 100 > without.all() * 125 && way.all() * 100 < whole.all() * 95, where + "a way behind a wall has some light of a lamp on its other side: " + told(way) + ", " + told(without) + " without");
        // How much light would look like that without any lamp
        const auto light_of = [&](const Seen& seen) {
            float low = 0, high = 8;
            for (int i = 0; i < 12; i++) {
                const float middle = (low + high) / 2;
                (draw(false, false, false, middle).all() < seen.all() ? low : high) = middle;
            }
            return (low + high) / 2;
        };
        float shares[Lamps::kMost];
        FireShadows::find_shares(lamps, room, 0, 0, 0, shares);
        const float all = light_of(whole);
        const auto compare = [&](const Seen& seen, float part, const char* what) {
            const float taken = 1 - light_of(seen) / all, told_part = FireShadows::seen_part(part, open);
            check(std::fabs(taken - told_part) < 0.09f, where + what + " takes what the rule says: " + std::to_string(taken) + " and " + std::to_string(told_part));
        };
        compare(one, shares[0], "the first");
        compare(other, shares[1], "the second");
        compare(both, shares[0] + shares[1], "both together");
        // How much of what one sees there is gone in the shadow of the first lamp
        const auto taken = [&](const Window& window, float strong) {
            const int all_there = draw(false, false, true, 1, 0, 0, window, strong).all();
            return 1 - static_cast<float>(draw(true, false, true, 1, 0, 0, window, strong).all()) / static_cast<float>(all_there);
        };
        if (open > 0) {
            const float without = taken({}, 1), noon = taken({2, 0}, 1), night = taken({0.12f, 0}, 1), beside = taken({2, 110}, 1), close = taken({2, 25}, 1);
            check(noon < 0.02f && without > 0.15f, where + "in the light of a window nobody sees the shadow of a lamp: " + std::to_string(noon) + " of the light instead of " + std::to_string(without));
            check(night > noon + 0.05f && night < without, where + "a pale light leaves some of it: " + std::to_string(night));
            check(std::fabs(beside - without) < 0.02f, where + "and far beside such a light it is as it was: " + std::to_string(beside));
            check(close > noon && close < without, where + "what comes back from there makes it paler close by: " + std::to_string(close));
            const float in_house = taken({0.12f, 0, true}, 1);
            check(in_house > night && in_house > 0.8f * without, where + "in a house a lamp keeps its shadow in that light: " + std::to_string(in_house));
        }
        for (const bool in_house : {false, true}) {
            const int lit = draw(false, false, true, 1, 0, 0, {2, 0, in_house}).all(), behind = draw(false, false, true, 1, 0, 0, {2, 0, in_house, true}).all();
            check(lit * 100 > whole.all() * 120 && std::abs(behind - whole.all()) * 100 < whole.all() * 6, where + (in_house ? "in a house" : "in a hall") + " no light of a window gets through a wall: " + std::to_string(behind) + ", " + std::to_string(lit) + " beside that and " + std::to_string(whole.all()) + " without it");
        }
        // Around the light of a window, but not in it. Its own is too weak there to count.
        const Window by_day{0.01f, 12};
        const float faint = taken(by_day, 0.03f), strong = taken(by_day, 1), weak = taken(by_day, 0.1f), alone = taken({}, 0.1f);
        if (open > 0) {
            check(std::fabs(faint) < 0.03f && strong > 0.10f, where + "beside the light of a window a lamp that adds hardly any throws no shadow: " + std::to_string(faint) + ", and a strong one does: " + std::to_string(strong));
            check(alone > weak + 0.05f, where + "in a room of torches one sees a weak one sooner than by day: " + std::to_string(alone) + " instead of " + std::to_string(weak));
        }
    }
    graphics.remove_block(mesh);
    for (const int one : {texture, target, structure}) graphics.remove_texture(one);
}

// In the shade of a wall nobody throws a second shadow, and behind a low thing only one that begins where the shade of that ends.
inline void test_behind_walls() {
    Lamp lamp;
    lamp.z = 30;
    lamp.reach = 96;
    lamp.colour = {1, 0.7f, 0.4f};
    lamp.flame = lamp.fixed = true;
    struct Wall {
        int from, till, side;  // on the way from that lamp, and how far it goes to one side
        float high;
    };
    const auto behind = [&](const Wall& wall, float x, float y) {
        LitBody body;
        body.x = x;
        body.y = y;
        body.wide = body.deep = 8;
        body.tall = 40;
        ThrownShadow shadow;
        std::array<float, 3> lit = {-1, -1, -1};
        if (!shadow.fall(lamp, lamp.wide(), body)) return lit;
        HeightMap heights({-20, -60, 220, 60}, 0);
        heights.rises.assign(static_cast<size_t>(heights.width) * static_cast<size_t>(heights.height), 0);
        for (int row = 0; row < wall.side + 60; row++) std::fill_n(heights.rises.begin() + row * heights.width + wall.from + 20, wall.till - wall.from, static_cast<int16_t>(wall.high * HeightMap::kSteps));
        float all[3];
        FireShadows::find_lit(heights, shadow, body, lamp, all);
        std::copy(std::begin(all), std::end(all), lit.begin());
        return lit;
    };
    const auto told = [](const std::array<float, 3>& lit) { return std::to_string(lit[0]) + ", " + std::to_string(lit[1]) + ", " + std::to_string(lit[2]); };
    const auto free = behind({40, 50, 60, 0}, 70, 0), low = behind({40, 50, 60, 14}, 70, 0), wall = behind({40, 50, 60, 34}, 70, 0), before_one = behind({80, 100, 60, 34}, 60, 0);
    check(free[0] == 1 && free[1] == 1 && free[2] == 1, "all light of a lamp arrives where nothing stands before it");
    check(low[0] < 0.1f && low[1] > 0.9f && low[2] > 0.9f, "the shade of a table ends, and behind that a shadow goes on: " + told(low));
    check(wall[0] < 0.1f && wall[1] < 0.1f && wall[2] < 0.1f, "none of it arrives behind a wall: " + told(wall));
    check(before_one[0] == 1 && before_one[2] < 0.1f, "before a wall there is a shadow, and none behind it: " + told(before_one));
    const auto foot = behind({80, 110, 60, 7}, 60, 0);
    check(foot[1] > 0.9f, "the foot of a wall takes nothing from it: " + told(foot));
    // It never jumps while its owner walks, whether to a wall behind him or past the end of one that hides the lamp.
    const auto jumps = [&](const Wall& there, float x, float y, float to_x, float to_y) {
        float most = 0;
        for (int step = 1; step <= 50; step++) {
            const auto was = behind(there, x + to_x * static_cast<float>(step - 1), y + to_y * static_cast<float>(step - 1)), now = behind(there, x + to_x * static_cast<float>(step), y + to_y * static_cast<float>(step));
            for (size_t i = 0; i < was.size(); i++) most = std::max(most, std::fabs(now[i] - was[i]));
        }
        return most;
    };
    const float towards = jumps({110, 130, 60, 34}, 50, 0, 1, 0), past = jumps({40, 50, 0, 34}, 80, -25, 0, 1);
    check(towards < 0.15f, "a shadow does not jump while somebody walks to a wall: " + std::to_string(towards));
    check(past < 0.25f, "nor when he comes out behind one: " + std::to_string(past));
}

// The lighter qualities say with the corners of a shadow how much of all light it takes. That has to be right along its whole way, or it is lost in the middle of a room where the
// other qualities have a clear one.
inline void test_taken(Graphics& graphics, Quality quality) {
    if (is_full(quality)) return;
    constexpr float kFades = 0.9f, kTall = 20, kEnough = 0.10f, kNoEdge = 0.04f;
    constexpr int kWide = 128, kHigh = 32;
    ShaderSet shaders(graphics);
    shaders.choose(quality);
    const int target = graphics.add_surface(kWide, kHigh);
    const std::string name = "in quality " + std::to_string(static_cast<int>(quality) + 1);
    for (const float open : {1.0f, 0.0f}) {
        const FireShadows::Around room{open > 0 ? 0.45f : 0.30f, open > 0 ? 0.2f : 0.05f, open, 0.35f + 0.35f * open, 0.5f * open};
        for (const float far : {25.0f, 50.0f, 75.0f, 115.0f}) {  // the last one only has what walls throw back, and that ends before his shadow does
            Lamps lamps;
            lamps.begin(true);
            for (const float x : {0.0f, 300.0f}) {  // the second one is far away
                Lamp lamp;
                lamp.x = x;
                lamp.z = 24;
                lamp.reach = 110;
                lamp.colour = {0.9f, 0.6f, 0.3f};
                lamp.fixed = lamp.flame = true;
                lamps.add(static_cast<int>(x), lamp, 10 - x / 100);
            }
            lamps.choose();
            LitBody body;
            body.x = far;
            body.wide = body.deep = 6;
            body.tall = kTall;
            const std::string where = name + (open > 0 ? " in a lit room " : " in a dark room ") + std::to_string(std::lround(far)) + " pixels from a lamp ";
            float shares[Lamps::kMost], counts[Lamps::kMost];
            const FireShadows::There here = FireShadows::find_shares(lamps, room, body.x, body.y, body.floor, shares);
            FireShadows::find_counts(shares, counts);
            ThrownShadow shadow;
            if (!shadow.fall(lamps.at(0), lamps.at(0).wide(), body)) {
                check(false, where + "a box has a shadow");
                continue;
            }
            const FireShadows::Taken taken = FireShadows::find_taken(lamps, room, body, shadow, 0, shares[0], here, counts[0], {1, 1, 1});
            // The canvas has what the corners say, and no edge where it begins to fade.
            graphics.set_target(target);
            graphics.clear(0);
            graphics.set_blending(false);  // It has no alpha.
            graphics.set_view(far, -kHigh / 2, kWide, kHigh, {0, 0, kWide, kHigh});
            graphics.set_shader(shaders[ShaderSet::kFireShadowBox]);
            float numbers[16 * ThrownShadow::kNumbers] = {};
            shadow.numbers[ThrownShadow::kBends] = taken.bends / FireShadows::kOfRed;
            std::copy(std::begin(shadow.numbers), std::end(shadow.numbers), numbers);
            put(graphics, "Thrown", numbers);
            const FireShadows::Limits seen = FireShadows::limits();
            put(graphics, "Plain", {seen.from / FireShadows::kOfRed, seen.all / FireShadows::kOfRed});
            Vertex* corner = graphics.quads(1, graphics.plain().texture);
            for (int i = 0; i < 4; i++) {
                const bool at_end = i == 1 || i == 2;
                *corner++ = {shadow.corners[i][0], shadow.corners[i][1], static_cast<uint32_t>(std::lround((at_end ? taken.ends : taken.begins) / FireShadows::kOfRed * 255)) | (at_end ? 0xff00ff00u : 0xff000000u), 0, 0};
            }
            graphics.set_shader(-1);
            graphics.set_blending(true);
            graphics.reset_target();
            std::vector<uint8_t> row(kWide * 4);
            graphics.read(target, {0, kHigh / 2, kWide, 1}, row.data());
            float most = 0;
            std::string worst;
            for (int i = static_cast<int>(body.wide) + 5; i < static_cast<int>(body.wide + kFades * kTall); i++) {
                float there[Lamps::kMost];
                FireShadows::find_shares(lamps, room, far + static_cast<float>(i) + 0.5f, 0, 0, there);
                const float drawn = static_cast<float>(row[static_cast<size_t>(i) * 4]) / 255 * FireShadows::kOfRed;
                const float wanted = std::min(FireShadows::seen_part(there[0] * counts[0], open), FireShadows::kMostTaken);
                if (std::fabs(drawn - wanted) < most) continue;
                most = std::fabs(drawn - wanted);
                worst = std::to_string(drawn) + " instead of " + std::to_string(wanted) + ", " + std::to_string(i) + " pixels behind it";
            }
            check(most < kEnough && !worst.empty(), where + "a shadow takes as much of all light as its lamp gives there: " + worst);
            const int end = std::min(static_cast<int>(shadow.corners[1][0] - far), kWide) - 2;
            const float left = static_cast<float>(row[static_cast<size_t>(end) * 4]) / 255;
            check(left < kNoEdge, where + "it ends without an edge: " + std::to_string(left) + " at its end, " + std::to_string(end) + " pixels behind it");
        }
    }
    graphics.remove_texture(target);
}

// Somebody who stands in the light of a window himself has no shadow from a lamp far away, and right before one he has. It comes back over the way that he walks out of there.
inline void test_who_stands_by_day() {
    const auto left = [](float share, float light, float part, float day) { return left_by_day(share, light, part, day); };
    const float far = left(0.26f, 1.9f, 1, 1.6f), half = left(0.26f, 1.9f, 0.5f, 1.6f), close = left(0.7f, 3, 1, 1.6f), pale = left(0.26f, 1.9f, 1, 0.2f), outside = left(0, 1.9f, 0, 0);
    check(far < 0.05f, "who stands in the light of a window has no shadow from a lamp far away: " + std::to_string(far));
    check(half > 0.35f && half < 0.75f, "half in that light he has half of it: " + std::to_string(half));
    check(close > 0.95f, "right before a flame he has one there as well: " + std::to_string(close));
    check(pale > 0.95f, "nor does the light of a pale night take it: " + std::to_string(pale));
    check(outside >= 1, "and outside of such a light nothing changes: " + std::to_string(outside));
}

// Between two windows a shadow of a lamp gets paler all along its way. The lighter qualities know that at three places only, so there it has to end where it is gone.
inline void test_between_windows(Graphics& graphics, Quality quality) {
    if (is_full(quality)) return;
    constexpr int kWide = 32, kHigh = 128;
    constexpr float kEnough = 0.12f, kHalo = 0.12f, kAround = 32;  // the last two as in window_shaders.h
    ShaderSet shaders(graphics);
    shaders.choose(quality);
    const int target = graphics.add_surface(kWide, kHigh);
    FireShadows::Around room{0.21f, 0.86f, 1, 0.7f, 0.5f};
    room.sun.count = 2;
    room.sun.thrown = 1;
    for (int i = 0; i < 2; i++) {
        SunPicture& picture = room.sun.pictures[i];
        picture = {i ? 72.0f : -32.0f, 54, {1, -0.3f, 0, -1}, 12, 31, 1};
        room.sun.light[i] = 1.6f;
    }
    Lamps lamps;
    lamps.begin(true);
    Lamp lamp;
    lamp.z = 30;
    lamp.reach = 96;
    lamp.colour = {2.3f, 1.2f, 0.5f};
    lamp.fixed = lamp.flame = true;
    lamps.add(1, lamp, 10);
    lamps.choose();
    for (const float far : {23.0f, 35.0f, 47.0f, 59.0f}) {
        LitBody body;
        body.y = far;
        body.wide = body.deep = 6;
        body.tall = 40;
        const std::string where = "in quality " + std::to_string(static_cast<int>(quality) + 1) + " between two windows, " + std::to_string(std::lround(far)) + " pixels from a lamp, ";
        float shares[Lamps::kMost], counts[Lamps::kMost];
        const FireShadows::There here = FireShadows::find_shares(lamps, room, body.x, body.y, body.floor, shares);
        FireShadows::find_counts(shares, counts);
        ThrownShadow shadow;
        if (!shadow.fall(lamps.at(0), lamps.at(0).wide(), body)) {
            check(false, where + "a box has a shadow");
            continue;
        }
        FireShadows::end_by_day(lamps, room, body, 0, shadow);
        const FireShadows::Taken taken = FireShadows::find_taken(lamps, room, body, shadow, 0, shares[0], here, counts[0], {1, 1, 1});
        graphics.set_target(target);
        graphics.clear(0);
        graphics.set_blending(false);
        graphics.set_view(-kWide / 2, far, kWide, kHigh, {0, 0, kWide, kHigh});
        graphics.set_shader(shaders[ShaderSet::kFireShadowBoxWindow]);
        float numbers[16 * ThrownShadow::kNumbers] = {}, at[4 * Sunlight::kMost] = {}, turn[4 * Sunlight::kMost] = {};
        for (int i = 0; i < 2; i++) {
            const SunPicture& picture = room.sun.pictures[i];
            const float place[4] = {picture.x, picture.y, picture.half, picture.tall};
            std::copy_n(place, 4, at + 4 * i);
            std::copy_n(picture.turn, 4, turn + 4 * i);
        }
        shadow.numbers[ThrownShadow::kBends] = taken.bends / FireShadows::kOfRed;
        std::copy(std::begin(shadow.numbers), std::end(shadow.numbers), numbers);
        put(graphics, "Thrown", numbers);
        put(graphics, "PictureAt", at);
        put(graphics, "PictureTurn", turn);
        put(graphics, "PictureLight", room.sun.light);
        put(graphics, "ThrownAround", room.sun.thrown);
        const FireShadows::Limits seen = FireShadows::limits();
        put(graphics, "Plain", {seen.from / FireShadows::kOfRed, seen.all / FireShadows::kOfRed});
        const auto coded = [](float part) { return static_cast<uint32_t>(std::lround(part * 255)); };
        Vertex* corner = graphics.quads(1, graphics.plain().texture);
        for (int i = 0; i < 4; i++) {
            const bool at_end = i == 1 || i == 2;
            const uint32_t colour = coded((at_end ? taken.ends : taken.begins) / FireShadows::kOfRed) | (at_end ? 0xff00u : 0) | coded(taken.light / 4) << 16 | coded(taken.by_fires[at_end ? 1 : 0]) << 24;
            *corner++ = {shadow.corners[i][0], shadow.corners[i][1], colour, 0, 0};
        }
        graphics.set_shader(-1);
        graphics.set_blending(true);
        graphics.reset_target();
        std::vector<uint8_t> column(kHigh * 4);
        graphics.read(target, {kWide / 2, 0, 1, kHigh}, column.data());
        float most = 0;
        std::string worst;
        for (int i = static_cast<int>(body.wide) + 5; i < 36; i++) {
            const float y = far + static_cast<float>(i) + 0.5f;
            float there[Lamps::kMost];
            const FireShadows::There place = FireShadows::find_shares(lamps, room, 0, y, 0, there);
            const float near = std::max(1 - std::max(std::min(room.sun.pictures[0].outside(0, y), room.sun.pictures[1].outside(0, y)), 0.0f) / kAround, 0.0f);
            const float day = kDaylight * room.sun.light[0] * kHalo * near * near, drawn = static_cast<float>(column[static_cast<size_t>(i) * 4]) / 255 * FireShadows::kOfRed;
            const float wanted = FireShadows::seen_of(std::min(FireShadows::seen_part(there[0], 1), FireShadows::kMostTaken), place.by_fires) * place.light / (place.light + day);
            if (std::fabs(drawn - wanted) < most) continue;
            most = std::fabs(drawn - wanted);
            worst = std::to_string(drawn) + " instead of " + std::to_string(wanted) + ", " + std::to_string(i) + " pixels behind it";
        }
        check(most < kEnough && !worst.empty(), where + "a shadow gets paler as the rule says: " + worst);
    }
    graphics.remove_texture(target);
}

// And it ends where the light of a window begins, softly. There only that one throws a shadow.
inline void test_end_in_light(Graphics& graphics, Quality quality) {
    if (is_full(quality)) return;
    constexpr int kWide = 96, kHigh = 32;
    constexpr float kFar = 40, kBegins = 26, kTall = 24;  // from the lamp to its owner, and from him to that light
    ShaderSet shaders(graphics);
    shaders.choose(quality);
    const int target = graphics.add_surface(kWide, kHigh);
    Lamp lamp;
    lamp.z = 24;
    lamp.reach = 110;
    lamp.colour = {0.9f, 0.6f, 0.3f};
    lamp.fixed = lamp.flame = true;
    LitBody body;
    body.x = kFar;
    body.wide = body.deep = 6;
    body.tall = kTall;
    ThrownShadow shadow;
    const std::string name = "in quality " + std::to_string(static_cast<int>(quality) + 1) + " ";
    const bool falls = shadow.fall(lamp, 150, body);
    check(falls, name + "a box has a shadow");
    if (!falls) return;
    // Half of all light there is that of the lamp, and there is as much as 1 without the window.
    const auto row_of = [&](float bright) {
        graphics.set_target(target);
        graphics.clear(0);
        graphics.set_blending(false);
        graphics.set_view(kFar, -kHigh / 2, kWide, kHigh, {0, 0, kWide, kHigh});
        graphics.set_shader(shaders[ShaderSet::kFireShadowBoxWindow]);
        float numbers[16 * ThrownShadow::kNumbers] = {}, at[4 * Sunlight::kMost] = {kFar + kBegins + 40, 0, 40, 40}, turn[4 * Sunlight::kMost] = {1, 0, 0, 1}, light[Sunlight::kMost] = {bright};
        shadow.numbers[ThrownShadow::kBends] = 0;
        std::copy(std::begin(shadow.numbers), std::end(shadow.numbers), numbers);
        put(graphics, "Thrown", numbers);
        put(graphics, "PictureAt", at);
        put(graphics, "PictureTurn", turn);
        put(graphics, "PictureLight", light);
        put(graphics, "ThrownAround", 1.0f);
        const FireShadows::Limits seen = FireShadows::limits();
        put(graphics, "Plain", {seen.from / FireShadows::kOfRed, seen.all / FireShadows::kOfRed});
        Vertex* corner = graphics.quads(1, graphics.plain().texture);
        for (int i = 0; i < 4; i++) *corner++ = {shadow.corners[i][0], shadow.corners[i][1], 0x00400080u | (i == 1 || i == 2 ? 0xff00u : 0), 0, 0};
        graphics.set_shader(-1);
        graphics.set_blending(true);
        graphics.reset_target();
        std::vector<uint8_t> row(kWide * 4);
        graphics.read(target, {0, kHigh / 2, kWide, 1}, row.data());
        std::vector<int> red(kWide);
        for (size_t i = 0; i < red.size(); i++) red[i] = row[4 * i];
        return red;
    };
    const std::vector<int> free = row_of(0), noon = row_of(2), pale = row_of(0.1f);
    const auto at = [](const std::vector<int>& row, float x) { return row[static_cast<size_t>(x)]; };
    const float in = kBegins + 4, before = 14;
    check(at(free, before) > 90 && at(free, in) > 60, name + "without a window it goes on: " + std::to_string(at(free, before)) + " and " + std::to_string(at(free, in)));
    check(at(noon, in) == 0 && at(noon, in + 8) == 0, name + "and it ends where the light of one begins: " + std::to_string(at(noon, in)));
    check(at(noon, before) * 100 > at(free, before) * 40, name + "before that it is still there: " + std::to_string(at(noon, before)) + " of " + std::to_string(at(free, before)));
    check(at(pale, in) > 0 && at(pale, in) < at(free, in), name + "a pale light leaves some of it: " + std::to_string(at(pale, in)));
    int step = 0;
    for (size_t i = static_cast<size_t>(before); i + 1 < noon.size(); i++) step = std::max(step, std::abs(noon[i] - noon[i + 1]));
    check(step < 40, name + "it does so without an edge: " + std::to_string(step) + " in a pixel");
    graphics.remove_texture(target);
}

}  // namespace beyond
