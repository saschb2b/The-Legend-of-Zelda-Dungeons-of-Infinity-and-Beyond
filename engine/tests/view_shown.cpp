// How much the game shows of a place in a room that it keeps dark, as the shaders work it out (kGameLight in view/body_shaders.h): the same as
// Lighting::Patch, and less for what the flat picture has further away from its lamps than it stands here, like the tops of walls and the heads of
// doors. A small light in an open door must not make them shine. But what hangs on a wall beside a lamp has all of its light.
//
//   test_view_shown
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "draw/graphics.h"
#include "draw_context.h"
#include "system_checks.h"
#include "view/body_shaders.h"
#include "view/lighting.h"
#include "view/shader_tools.h"
#include "view/shaders.h"

using namespace beyond;

namespace {

constexpr int kFar = 128;  // pixels of the room, one beside the other on a canvas

constexpr const char* kPlaces = R"(
attribute vec3 in_Position;
attribute vec4 in_Colour;
attribute vec2 in_TextureCoord;
uniform mat4 gm_Matrices[5];
varying vec2 place;
void main() {
    place = in_Position.xy;
    gl_Position = gm_Matrices[4] * vec4(in_Position, 1.0);
}
)";
constexpr const char* kShownThere = R"(
varying vec2 place;
uniform float High, Further;
uniform vec3 Faces;
void main() { gl_FragColor = vec4(High > 0.0 ? shown_high(vec3(place, High), Faces) : shown_further(place, Further, Faces), 1.0); }
)";

class Tester {
public:
    bool start() {
        std::string error;
        if (!test::open_context(kFar, 1)) return false;
        if (!graphics_.start(test::find, error)) return printf("%s\n", error.c_str()), false;
        text_ = std::string(kPrecision) + kLight + kGameLight + kShownThere;
        shader_ = graphics_.add_shader("shown", kPlaces, text_.c_str());
        canvas_ = graphics_.add_surface(kFar, 1);
        return shader_ >= 0;
    }
    void stop() {
        graphics_.stop();
        test::close_context();
    }

    // How much is shown along a row of the room, from 0 to 1, with these lamps, of what looks up or to the east.
    std::vector<float> row(const std::vector<Lighting::Patch>& lamps, float further, float high = 0, bool looks_east = false) {
        float places[4 * Lighting::kPatches] = {}, hues[3 * Lighting::kPatches] = {};
        for (size_t i = 0; i < lamps.size(); i++) {
            const float values[] = {static_cast<float>(lamps[i].x), static_cast<float>(lamps[i].y), static_cast<float>(1 / lamps[i].reach), static_cast<float>(lamps[i].hangs)};
            std::copy(std::begin(values), std::end(values), places + 4 * i);
            std::fill_n(hues + 3 * i, 3, static_cast<float>(lamps[i].bright));
        }
        graphics_.set_target(canvas_);
        graphics_.clear(0);
        graphics_.set_shader(shader_);
        put(graphics_, "Patches", places);
        put(graphics_, "PatchHues", hues);
        put(graphics_, "Everywhere", {0, 0, 0});
        put(graphics_, "Strength", {1, 1, 0.08f, 0});  // the last is that of a room without any light of its own
        put(graphics_, "Further", further);
        put(graphics_, "High", high);
        put(graphics_, "Faces", {looks_east ? 1.0f : 0.0f, 0, looks_east ? 0.0f : 1.0f});
        put_part(graphics_, graphics_.plain().texture, {0, 0, kFar, 1}, {});
        graphics_.set_shader(-1);
        graphics_.reset_target();
        std::vector<uint8_t> bytes(static_cast<size_t>(4 * kFar));
        graphics_.read(canvas_, {0, 0, kFar, 1}, bytes.data());
        std::vector<float> shown;
        for (size_t i = 0; i < bytes.size(); i += 4) shown.push_back(static_cast<float>(bytes[i]) / 255);
        return shown;
    }

private:
    Graphics graphics_;
    std::string text_;  // of the shader, which is translated when it is used first
    int shader_ = -1, canvas_ = 0;
};

// The two lights of an open door to a lit room, and a torch, as Lighting::add_lamps makes them of the game's.
const std::vector<Lighting::Patch> kDoor = {{20.5, 0.5, 45, 1.32}, {20.5, 0.5, 30, 1.32}}, kTorch = {{20.5, 0.5, 96, 2.2}};

void test_same(Tester& tester) {
    for (const auto& lamps : {kDoor, kTorch}) {
        const std::vector<float> shown = tester.row(lamps, 0);
        double most = 0;
        for (int x = 0; x < kFar; x++) {
            double lit = 0;
            for (const Lighting::Patch& lamp : lamps) lit += lamp.light(x + 0.5, 0.5);
            most = std::max(most, std::fabs(std::min(lit, 1.0) - static_cast<double>(shown[static_cast<size_t>(x)])));
        }
        check(most < 0.01, "the shaders show as much of a place as Lighting does: " + std::to_string(most));
    }
}

void test_further(Tester& tester) {
    constexpr float kTop = 24, kHead = 32;  // relief_shaders.h
    const size_t here = 20, along = 60;
    const std::vector<float> below = tester.row(kDoor, 0), top = tester.row(kDoor, kTop), head = tester.row(kDoor, 0, kHead);
    check(below[here] > 0.99f, "the floor in an open door is lit");
    check(top[here] < 0.3f, "the top of the wall over it is not: " + std::to_string(top[here]));
    check(head[here] < 0.55f, "and the head of its frame less: " + std::to_string(head[here]));
    const std::vector<float> beside = tester.row(kTorch, 0), over = tester.row(kTorch, kTop);
    check(over[here] > 0.95f, "over a torch the top of a wall is lit: " + std::to_string(over[here]));
    check(over[along] > beside[along] * 0.6f, "and so it is further along the wall: " + std::to_string(over[along]) + " of " + std::to_string(beside[along]));
}

// The flat picture has the lamp in the middle of a wall, and that of this view hangs before it. `kFace` is where that wall stands there.
void test_on_wall(Tester& tester) {
    constexpr int kFace = 36, kLampBefore = 6;
    constexpr double kDrawnAt = 20.5;
    constexpr float kLampHigh = 20, kPotHigh = 10;
    std::vector<Lighting::Patch> on_wall = {{kDrawnAt, 0.5, 64, 2.2}}, elsewhere = on_wall;
    on_wall[0].hangs = 1000 + kFace + kLampBefore - kDrawnAt;
    const std::vector<float> beside = tester.row(on_wall, 0, kLampHigh, true), before = tester.row(elsewhere, 0, kLampHigh, true);
    check(beside[kFace] > 0.95f, "what hangs on a wall beside a lamp has all of its light: " + std::to_string(beside[kFace]) + ", and not " + std::to_string(before[kFace]));
    const std::vector<float> floor = tester.row(on_wall, 0), same = tester.row(elsewhere, 0);
    check(floor == same, "the floor before it is as light as in the flat picture");
    const std::vector<float> pots = tester.row(on_wall, 0, kPotHigh), are = tester.row(elsewhere, 0, kPotHigh);
    double most = 0;
    for (size_t x = kFace + 20; x < kFar; x++) most = std::max(most, static_cast<double>(std::fabs(pots[x] - are[x])));
    check(most < 0.02, "and so is what stands on that: " + std::to_string(most));
}

}  // namespace

int main() {
    Tester tester;
    if (!tester.start()) return 1;
    test_same(tester);
    test_further(tester);
    test_on_wall(tester);
    tester.stop();
    return result();
}
