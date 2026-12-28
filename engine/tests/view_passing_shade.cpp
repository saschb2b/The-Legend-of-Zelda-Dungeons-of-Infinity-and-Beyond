// The shadow of something large that swims far above a room (view/passing_shade.h): how large it is and how soft, that it glides and bends without a jump, and that the
// canvas has what whoever stands in it is told.
#include "view/passing_shade.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "draw/graphics.h"
#include "draw_context.h"
#include "system_checks.h"
#include "view/shader_set.h"

using namespace beyond;

namespace {

constexpr int kWide = 256, kDeep = 160;  // pixels of the part of a room that is looked at
constexpr float kStrength = 0.8f;

PassingShade shade_at(float bend, float turned = 0) {
    PassingShade shade;
    shade.strength = kStrength;
    shade.x = kWide / 2.0f;
    shade.y = kDeep / 2.0f;
    shade.across = std::cos(turned);
    shade.down = std::sin(turned);
    shade.bend = bend;
    return shade;
}

template <typename Look>
void each_place(const Look& look) {
    for (int y = 0; y < kDeep; y++) {
        for (int x = 0; x < kWide; x++) look(x + 0.5, y + 0.5);
    }
}

void test_shape() {
    const PassingShade shade = shade_at(0.2f), none;
    double left = kWide, right = 0, top = kDeep, bottom = 0, most = 0, steepest = 0;
    each_place([&](double x, double y) {
        const double dark = static_cast<double>(shade.at(x, y));
        most = std::max(most, dark);
        steepest = std::max({steepest, std::fabs(static_cast<double>(shade.at(x + 1, y)) - dark), std::fabs(static_cast<double>(shade.at(x, y + 1)) - dark)});
        check(none.at(x, y) == 0, "where there is none nothing gets darker");
        if (dark < 0.1) return;
        left = std::min(left, x), right = std::max(right, x), top = std::min(top, y), bottom = std::max(bottom, y);
    });
    check(std::fabs(right - left - 162) < 10 && bottom - top > 45 && bottom - top < 80, "its body is " + std::to_string(right - left) + " long and " + std::to_string(bottom - top) + " wide");
    check(std::fabs(most - static_cast<double>(kStrength)) < 1e-4, "and takes no more than it may: " + std::to_string(most));
    check(steepest < 0.25, "its edge is soft: " + std::to_string(steepest) + " less a pixel further");
    // Its head goes first.
    double before = 0, behind = 0;
    each_place([&](double x, double y) { (x > kWide / 2.0 ? before : behind) += static_cast<double>(shade.at(x, y)); });
    check(before > 1.5 * behind, "its broad end is in front: " + std::to_string(before) + " and " + std::to_string(behind));
}

// Whichever way it goes it is the same, and the other half of its bend is the first one from the other side.
void test_sides() {
    float most = 0, turns = 0;
    const PassingShade one = shade_at(0.15f), other = shade_at(0.65f), turned = shade_at(0.15f, 1.5707963f);
    each_place([&](double x, double y) {
        most = std::max(most, std::fabs(one.at(x, y) - other.at(x, kDeep - y)));
        const double across = x - kWide / 2.0, down = y - kDeep / 2.0;
        turns = std::max(turns, std::fabs(one.at(x, y) - turned.at(kWide / 2.0 - down, kDeep / 2.0 + across)));
    });
    check(most < 1e-3f, "it bends to both sides alike: " + std::to_string(most));
    check(turns < 1e-3f, "and is the same whichever way it goes: " + std::to_string(turns));
}

void test_moving() {
    constexpr int kSteps = 720;
    const auto at_step = [](int step) {
        PassingShade shade = shade_at(0);
        shade.swim(kWide / 2.0 - 216, kDeep / 2.0, kWide / 2.0 + 216, kDeep / 2.0, static_cast<float>(step) / kSteps, kSteps);
        return shade;
    };
    float most = 0, back = 0, between = 0, tail[2] = {0, 0};
    for (int step = 1; step <= kSteps; step += 7) {
        const PassingShade before = at_step(step - 1), now = at_step(step);
        PassingShade early = now, half = now;
        early.early = 1;
        half.early = 0.5f;
        each_place([&](double x, double y) {
            if (static_cast<int>(x + y) % 3) return;
            const float a = before.at(x, y), b = now.at(x, y), middle = half.at(x, y);
            most = std::max(most, std::fabs(b - a));
            back = std::max(back, std::fabs(early.at(x, y) - a));
            between = std::max(between, std::max(std::min(a, b) - middle, middle - std::max(a, b)));
        });
        float all = 0, aside = 0;
        for (float y = 0; y < kDeep; y++) {
            const float dark = now.at(static_cast<double>(now.x - 0.35f * now.length), static_cast<double>(y));
            all += dark;
            aside += dark * (y - kDeep / 2.0f);
        }
        if (all > 0) tail[0] = std::min(tail[0], aside / all), tail[1] = std::max(tail[1], aside / all);
    }
    check(most < 0.15f, "it glides: " + std::to_string(most) + " at one place in a step");
    check(back < 2e-3f && between < 0.04f, "between two steps it is between them: " + std::to_string(back) + ", " + std::to_string(between));
    check(tail[0] < -6 && tail[1] > 6, "a bend goes through its tail: " + std::to_string(tail[0]) + " to " + std::to_string(tail[1]));
}

void test_canvas(Graphics& graphics, Quality quality) {
    ShaderSet shaders(graphics);
    shaders.choose(quality);
    const int canvas = graphics.add_surface(kWide, kDeep);
    const std::string name = "in quality " + std::to_string(static_cast<int>(quality) + 1) + " ";
    for (const float turned : {0.0f, 0.6f, 2.4f}) {
        PassingShade shade = shade_at(0.4f, turned);
        shade.speed = 0.6f;
        shade.early = 0.5f;
        graphics.set_target(canvas);
        graphics.clear(0);
        graphics.set_view(0, 0, kWide, kDeep, {0, 0, kWide, kDeep});
        shade.draw(graphics, shaders);
        shade.draw(graphics, shaders);  // Two on each other are no darker than one.
        graphics.reset_target();
        std::vector<uint8_t> seen(static_cast<size_t>(kWide * kDeep * 4));
        graphics.read(canvas, {0, 0, kWide, kDeep}, seen.data());
        float less = 0, most = 0, body = 0, all = 0;
        int others = 0;
        size_t at = 0;
        each_place([&](double x, double y) {
            const float dark = static_cast<float>(seen[at + 3]) / 255, told = shade.at(x, y);
            less = std::max(less, told - dark);
            most = std::max(most, dark);
            body += told;
            all += dark;
            others += seen[at] + seen[at + 1] + seen[at + 2];
            at += 4;
        });
        check(less < 0.08f && most < kStrength + 0.01f, name + "whoever stands in it is told no more than the canvas has: " + std::to_string(less) + ", at most " + std::to_string(most));
        check(all > 1.08f * body && all < 1.4f * body, name + "its fins and feelers are only on that: " + std::to_string(all / body));
        check(others == 0, name + "and it takes nothing but the main light");
    }
    graphics.remove_texture(canvas);
}

}  // namespace

int main() {
    test_shape();
    test_sides();
    test_moving();
    if (!test::open_context(64, 64)) return 1;
    {
        Graphics graphics;
        std::string error;
        if (!graphics.start(test::find, error)) return printf("%s\n", error.c_str()), 1;
        for (const Quality quality : {Quality::kSmallest, Quality::kBest}) test_canvas(graphics, quality);
        graphics.stop();
    }
    test::close_context();
    return result();
}
