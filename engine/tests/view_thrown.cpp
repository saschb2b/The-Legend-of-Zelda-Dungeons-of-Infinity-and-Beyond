// The shadow that one lamp throws behind one body (view/thrown_shadow.h): it falls away from where that lamp is, takes all of its light and none of the others', gets wider
// and lower on its way, goes up on what stands behind, ends in time, goes with a lamp that moves without a jump, and fades slowly when who throws it leaps.
#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "system_checks.h"
#include "view/fire_shade.h"
#include "view/fire_shadows.h"
#include "view/height_map.h"
#include "view/leaps.h"
#include "view/thrown_shadow.h"

using namespace beyond;

namespace {

constexpr float kX = 300, kY = 200, kReach = 120;
constexpr const char* kShapes[] = {"box", "round thing", "figure"};

Lamp lamp_at(float across, float down, float high) {
    Lamp lamp;
    lamp.x = kX + across;
    lamp.y = kY + down;
    lamp.z = high;
    lamp.reach = kReach;
    lamp.colour = {1.2f, 0.75f, 0.35f};
    lamp.flame = lamp.fixed = true;
    return lamp;
}

LitBody body_of(LitBody::Shape shape) {
    LitBody body;
    body.shape = shape;
    body.x = kX;
    body.y = kY;
    body.wide = 8;
    body.deep = shape == LitBody::kFigure ? 5 : 8;
    body.tall = 24;
    body.reach = 24;
    return body;
}

float kept(const ThrownShadow& shadow, float across, float down, float high = 0) {
    ShadeOfLamps all;
    all.until[0] = shadow.until(kX + across, kY + down);
    return all.kept(0, high);
}

// Around the body, a pixel apart
template <typename Look>
void each_place(const Look& look) {
    for (int down = -100; down <= 100; down++) {
        for (int across = -100; across <= 100; across++) look(static_cast<float>(across), static_cast<float>(down));
    }
}

void test_way(LitBody::Shape shape) {
    const std::string name = kShapes[shape];
    for (int turn = 0; turn < 24; turn++) {
        const float way = static_cast<float>(turn) * 0.2618f, from_x = -50 * std::cos(way), from_y = -50 * std::sin(way);
        ThrownShadow shadow;
        check(shadow.fall(lamp_at(from_x, from_y, 30), kReach, body_of(shape)), "a " + name + " beside a lamp has a shadow");
        float across = 0, down = 0, all = 0, before = 0, furthest = 0;
        each_place([&](float x, float y) {
            const float dark = kept(shadow, x, y), along = (x * std::cos(way) + y * std::sin(way));
            across += x * dark;
            down += y * dark;
            all += dark;
            if (along < -12) before = std::max(before, dark);
            if (dark > 0.05f) furthest = std::max(furthest, std::hypot(x, y));
        });
        const float turned = std::remainder(std::atan2(down, across) - way, 6.2832f) * 57.2958f;
        check(std::fabs(turned) < 3, "the shadow of a " + name + " falls away from its lamp: " + std::to_string(turned) + " degrees beside that");
        check(before == 0, "and there is none before it: " + std::to_string(before));
        check(all > 100 && furthest < 2.5f * 24 + 12, "it is as long as it may be: " + std::to_string(furthest));
        const float x = 14 * std::cos(way), y = 14 * std::sin(way);
        check(kept(shadow, x, y) == 1, "right behind it nothing of that lamp arrives: " + std::to_string(kept(shadow, x, y)));
        check(kept(shadow, -y * 1.5f, x * 1.5f) == 0 && kept(shadow, y * 1.5f, -x * 1.5f) == 0, "and beside it all of it");
    }
}

// Two lamps throw two, each takes only its own light, and where they cross both are gone.
void test_two() {
    const LitBody body = body_of(LitBody::kRound);
    ThrownShadow one, other;
    check(one.fall(lamp_at(-50, 0, 30), kReach, body) && other.fall(lamp_at(0, -50, 30), kReach, body), "two lamps throw two shadows");
    check(kept(one, 20, 0) == 1 && kept(other, 20, 0) == 0 && kept(one, 0, 20) == 0 && kept(other, 0, 20) == 1, "each falls away from its own");
    check(kept(one, 9, 9) > 0.1f && kept(other, 9, 9) > 0.1f, "and at its foot they meet");
}

// Where a light comes from that nobody sees, a dark place without a reason would look like smoke. So about half of it is left there.
void test_unseen() {
    for (const LitBody::Shape shape : {LitBody::kBox, LitBody::kRound, LitBody::kFigure}) {
        Lamp lamp = lamp_at(-50, 0, 60);
        lamp.unseen = true;
        ThrownShadow shadow;
        check(shadow.fall(lamp, kReach, body_of(shape)), "it throws a shadow all the same");
        const float left = 1 - kept(shadow, 12, 0);
        check(left > 0.35f && left < 0.65f, std::string("in a light from nowhere the shadow of a ") + kShapes[shape] + " leaves about half: " + std::to_string(left));
    }
}

// The way from the lamp over the top of the body says how high a wall behind it is dark.
void test_climbing(float high) {
    for (const LitBody::Shape shape : {LitBody::kBox, LitBody::kRound}) {
        ThrownShadow shadow;
        const LitBody body = body_of(shape);
        check(shadow.fall(lamp_at(-40, 0, high), kReach, body), "it throws one");
        shadow.climb(1, 0);
        for (const float behind : {14.0f, 20.0f, 28.0f}) {
            const float edge = high > body.tall ? 48.0f : 32.0f, top = high + (body.tall - high) * (40 + behind) / edge, until = shadow.until(kX + behind, kY) * FireShade::kHighest;
            check(std::fabs(until - std::clamp(top, 0.0f, FireShade::kHighest)) < 1.5f, std::string("on a wall behind a ") + kShapes[shape] + " it gets up to " + std::to_string(top) + ": " + std::to_string(until));
        }
    }
}

// What is lower than the lamp has a short one if that is high, and a long one if it is not. And with its distance it gets wider.
void test_length() {
    const auto length = [](float high) {
        ThrownShadow shadow;
        if (!shadow.fall(lamp_at(-50, 0, high), kReach, body_of(LitBody::kBox))) return 0.0f;
        float last = 0;
        for (float across = 0; across < 100; across++) last = kept(shadow, across, 0) > 0.1f ? across : last;
        return last;
    };
    check(length(70) > 9 && length(70) + 8 < length(40) && length(40) < length(26) + 1, "the higher a lamp the shorter the shadow: " + std::to_string(length(70)) + ", " + std::to_string(length(40)) + " and " + std::to_string(length(26)));
    ThrownShadow shadow;
    shadow.fall(lamp_at(-30, 0, 24), kReach, body_of(LitBody::kBox));
    const auto width = [&](float across) {
        float wide = 0;
        for (float down = -60; down <= 60; down += 0.5f) wide += kept(shadow, across, down) * 0.5f;
        return wide / kept(shadow, across, 0);
    };
    check(width(12) > 15 && width(30) > width(12) * 1.25f, "it gets wider on its way: " + std::to_string(width(12)) + " and " + std::to_string(width(30)));
}

// On an empty floor no place says where it ends. If something stands behind its owner it is there as far as that, and dark.
void test_ends() {
    for (const LitBody::Shape shape : {LitBody::kBox, LitBody::kRound, LitBody::kFigure}) {
        const std::string name = kShapes[shape];
        ThrownShadow ends, climbs;
        check(ends.fall(lamp_at(-40, 0, 20), kReach, body_of(shape)), "a " + name + " throws one");
        climbs = ends;
        ends.climb(0, 0);
        climbs.climb(1, 0);
        float most = 0, last = kept(ends, 14, 0);
        for (float across = 14; across <= 90; across += 0.5f) {
            const float here = kept(ends, across, 0);
            most = std::max(most, last - here);
            last = here;
        }
        check(kept(ends, 14, 0) > 0.8f && last == 0, "that of a " + name + " is dark behind him and gone further on");
        check(most < 0.04f, "and nowhere it ends at once: " + std::to_string(most) + " less half a pixel further");
        check(kept(climbs, 50, 0) > kept(ends, 50, 0) + 0.25f, "it goes on to what it climbs: " + std::to_string(kept(climbs, 50, 0)) + " instead of " + std::to_string(kept(ends, 50, 0)));
    }
}

// Who leaps leaves the shadow at his feet: light gets through below him, and it begins where that ends. So it goes away from him and from the lamp bit by bit, but not from the
// foot of a wall that it climbs.
void test_lifted() {
    for (const LitBody::Shape shape : {LitBody::kBox, LitBody::kRound, LitBody::kFigure}) {
        const std::string name = kShapes[shape];
        LitBody body = body_of(shape);
        const auto thrown = [&](float lift) {
            body.lift = lift;
            ThrownShadow shadow;
            check(shadow.fall(lamp_at(-50, 0, 40), kReach, body), "a " + name + " that is " + std::to_string(lift) + " above the floor throws a shadow");
            return shadow;
        };
        const ThrownShadow stands = thrown(0), leaps = thrown(12);
        const auto begins = [&](const ThrownShadow& shadow) {
            float across = 0;
            while (across < 100 && kept(shadow, across, 0) < 0.5f) across += 0.5f;
            return across;
        };
        // 50 is the way to the middle of the body, and a box begins 8 before that.
        const float to = (shape == LitBody::kFigure ? 50.0f : 42.0f) * 40 / 28 - 50;
        check(begins(stands) < 3 && std::fabs(begins(leaps) - to) < 4, "that of a " + name + " in the air begins " + std::to_string(begins(leaps)) + " behind its middle and should " + std::to_string(to));
        float most = 0;
        ThrownShadow before = stands;
        for (float lift = 0.5f; lift <= 12; lift += 0.5f) {
            const ThrownShadow now = thrown(lift);
            each_place([&](float x, float y) { most = std::max(most, std::fabs(kept(now, x, y) - kept(before, x, y))); });
            before = now;
        }
        check(most < 0.6f, "it leaves a " + name + " bit by bit: " + std::to_string(most) + " at one place with half a pixel");
        ThrownShadow climbs = leaps;
        climbs.climb(1, 50 + 24);  // a wall 24 behind it
        check(kept(climbs, 25, 0) > 0.9f && kept(climbs, 25, 0, 30) > 0.5f && kept(climbs, to - 6, 0) < 0.1f, "on a wall it stays, and on the floor before that it does not");
        ThrownShadow above = thrown(45);
        above.climb(1, 50 + 24);
        float floor = 0;
        for (float across = 0; across < 18; across++) floor = std::max(floor, kept(above, across, 0));
        check(floor == 0 && kept(above, 25, 0, 30) > 0.5f, "over a lamp there is none of a " + name + " on the floor, but a wall keeps its own: " + std::to_string(floor));
    }
}

// While he goes up it gets lower on that wall, and after that it fades below it. Neither is gone within a few pictures.
void test_leaving() {
    for (const float climbs : {0.0f, 0.5f, 1.0f}) {
        check(ThrownShadow::left_of(0, climbs) == 1 && ThrownShadow::left_of(ThrownShadow::kLeaves, climbs) == 1 && ThrownShadow::left_of(ThrownShadow::kGone, climbs) == 0,
              "who walks has all of his shadow, and who is high in the air none");
    }
    LitBody body = body_of(LitBody::kFigure);
    std::vector<float> walls, feet, floors;
    for (; body.parted <= ThrownShadow::kGone; body.parted += static_cast<float>(Leaps::kInAStep)) {
        ThrownShadow shadow;
        float wall = 0, foot = 0, floor = 0;
        if (shadow.fall(lamp_at(-50, 0, 40), kReach, body)) {
            floor = kept(shadow, 12, 0);
            shadow.climb(1, 50 + 24);
            for (int i = 0; i < 10; i++) wall += kept(shadow, 23.5f, 0, static_cast<float>(5 + i)) / 10;
            foot = kept(shadow, 23.5f, 0);
        }
        walls.push_back(wall);
        feet.push_back(foot);
        floors.push_back(floor);
    }
    const auto passes = [&](const std::vector<float>& all, int least, const char* where) {
        float most = 0;
        int fading = 0;
        for (size_t i = 1; i < all.size(); i++) {
            most = std::max(most, std::fabs(all[i] - all[i - 1]));
            fading += all[i] < 0.98f * all[0] && all[i - 1] > 0.02f;
        }
        check(all[0] > 0.9f && all.back() == 0 && fading >= least && most < 0.4f, std::string("that of who leaps leaves ") + where + " in " + std::to_string(fading) + " steps, " + std::to_string(most) + " in one of them at most");
    };
    passes(walls, 5, "a wall");
    passes(feet, 3, "the floor before it");
    passes(floors, 8, "a floor without one");
}

// A lamp that goes on by a pixel moves only the edges.
void test_moving() {
    for (const LitBody::Shape shape : {LitBody::kBox, LitBody::kRound, LitBody::kFigure}) {
        float most = 0, sum = 0;
        for (int step = 0; step < 120; step++) {
            const auto thrown = [&](int at) {
                ThrownShadow shadow;
                const float way = static_cast<float>(at) * 0.02f;  // a pixel around the body
                shadow.fall(lamp_at(-50 * std::cos(way), -50 * std::sin(way), 26), kReach, body_of(shape));
                return shadow;
            };
            const ThrownShadow before = thrown(step), after = thrown(step + 1);
            float now = 0;
            each_place([&](float x, float y) {
                if (static_cast<int>(x + y) % 3) return;
                const float change = std::fabs(kept(after, x, y) - kept(before, x, y));
                most = std::max(most, change);
                now += change;
            });
            sum = std::max(sum, now * 3);
        }
        check(most < 0.85f && sum < 110, std::string("the shadow of a ") + kShapes[shape] + " goes with its lamp: " + std::to_string(most) + " at one place, " + std::to_string(sum) + " in all");
    }
    // Who carries a lamp throws none in its light, and whoever comes close to a flame loses his bit by bit.
    Lamp lamp = lamp_at(0, -7, 18);
    lamp.fixed = false;
    ThrownShadow shadow;
    check(!shadow.fall(lamp, kReach, body_of(LitBody::kFigure)), "who carries a lamp has no shadow from it");
    // The player wears one at his side, which swings. Nothing that is his has one from it, and whoever stands beside him has all of his.
    lamp.worn = 0;
    for (const float aside : {4.0f, 9.0f, 14.0f, 22.0f}) {
        lamp.x = kX - aside;
        LitBody body = body_of(LitBody::kFigure);
        check(aside < 9 || (shadow.fall(lamp, kReach, body) && kept(shadow, 12, 0) > 0.9f), "somebody " + std::to_string(aside) + " beside a lamp that the player wears throws a shadow");
        body.whom = 0;
        check(!shadow.fall(lamp, kReach, body), "but neither the player himself nor what he holds " + std::to_string(aside) + " away from it");
        body.whom = 1;
        check(aside < 9 || shadow.fall(lamp, kReach, body), "and his friend " + std::to_string(aside) + " beside it does, too");
    }
}

// What a shadow takes of its lamp's light on a floor comes back beside it, so it has to know that.
void test_takes() {
    for (const LitBody::Shape shape : {LitBody::kBox, LitBody::kRound, LitBody::kFigure}) {
        for (const float far : {24.0f, 45.0f}) {
            const LitBody body = body_of(shape);
            ThrownShadow shadow;
            check(shadow.fall(lamp_at(-far, far / 4, 20), kReach, body), "a lamp throws a shadow behind it");
            float sum = 0;
            each_place([&](float x, float y) {
                const float near = std::max(1 - ((x + far) * (x + far) + (y - far / 4) * (y - far / 4)) / (kReach * kReach), 0.0f);
                if (std::fabs(x) > body.wide || std::fabs(y) > body.deep) sum += near * near * kept(shadow, x, y);
            });
            check(std::fabs(shadow.takes - sum) < 0.15f * sum, std::string("the shadow of a ") + kShapes[shape] + " says that it takes " + std::to_string(shadow.takes) + " of the light of a lamp " + std::to_string(far) + " away, and takes " + std::to_string(sum));
        }
    }
}

// The light of a lamp may end before the middle of what stands in it. Then nothing of its shadow lies behind that, and a counter on the way keeps as much of that light from all
// three places that FireShadows::find_lit asks.
void test_short() {
    HeightMap heights({kX - 150, kY - 40, kX + 40, kY + 40}, 0);
    for (int row = 0; row < heights.height; row++) {
        for (int column = 90; column < 98; column++) heights.rises[static_cast<size_t>(row * heights.width + column)] = static_cast<int16_t>((16 * HeightMap::kSteps) & ~HeightMap::kBits);
    }
    for (const LitBody::Shape shape : {LitBody::kBox, LitBody::kRound, LitBody::kFigure}) {
        const LitBody body = body_of(shape);
        Lamp lamp = lamp_at(-119, 0, 20);
        lamp.colour = {4, 3, 2};
        ThrownShadow shadow;
        float lit[3] = {};
        const std::string name = std::string("a ") + kShapes[shape] + " at the end of a lamp's light";
        check(shadow.fall(lamp, kReach, body) && shadow.corners[1][0] < body.x, name + " throws a shadow that ends below it");
        FireShadows::find_lit(heights, shadow, body, lamp, lit);
        check(std::fabs(lit[0]) < 0.1f && lit[1] == lit[0] && lit[2] == lit[0], name + " behind a counter has " + std::to_string(lit[0]) + ", " + std::to_string(lit[1]) + " and " + std::to_string(lit[2]) + " of that");
    }
}

}  // namespace

int main() {
    for (const LitBody::Shape shape : {LitBody::kBox, LitBody::kRound, LitBody::kFigure}) test_way(shape);
    test_two();
    test_unseen();
    test_climbing(26);
    test_climbing(40);
    test_climbing(16);
    test_length();
    test_ends();
    test_lifted();
    test_leaving();
    test_moving();
    test_takes();
    test_short();
    return result();
}
