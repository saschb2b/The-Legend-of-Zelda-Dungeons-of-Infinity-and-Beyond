// The light of what flies and burns (view/shot_lights.h): in a dark room it is as it was, in a lit one stronger. There it grows and goes softly, stays where a shot has hit
// something, and many at a time do not make the room blink.
#include <algorithm>
#include <cmath>
#include <string>

#include "system_checks.h"
#include "view/shot_lights.h"

using namespace beyond;

namespace {

Lamp lamp_at(float x) {
    Lamp lamp;
    lamp.x = x;
    lamp.reach = 60;
    lamp.colour = {0.4f, 0.2f, 0.05f};
    return lamp;
}

float light_of(const ShotLights& shots, float open) {
    float sum = 0;
    for (const ShotLights::Light& one : shots.all()) sum += shots.in(one, open).sum();
    return sum;
}

void test_one() {
    ShotLights shots;
    const float dark = lamp_at(0).sum();
    float last = 0, largest = 0;
    for (int step = 0; step < 8; step++) {
        shots.carry(-7, lamp_at(static_cast<float>(step) * 4), 1);
        shots.step(1);
        const float lit = light_of(shots, 1);
        check(std::fabs(light_of(shots, 0) - dark) < 1e-5f && shots.in(shots.all()[0], 0).reach == 60, "in a dark room it is as it was, from its first step on");
        check(lit >= last, "in a lit one it grows");
        largest = std::max(largest, lit - last);
        last = lit;
    }
    check(std::fabs(last - 3 * dark) < 1e-4f && std::fabs(shots.in(shots.all()[0], 1).reach - 108) < 1e-3f, "until it is three times as strong, and it gets further");
    check(largest <= 3 * dark / 4 + 1e-4f, "over four steps");
    int steps = 0;
    for (; steps < 20 && !shots.all().empty(); steps++) {
        shots.step(1);
        if (shots.all().empty()) break;
        const Lamp lamp = shots.in(shots.all()[0], 1);
        check(lamp.x == 28 && lamp.sum() < last && last - lamp.sum() <= 3 * dark / 10 + 1e-4f, "where it has hit something its light goes out");
        check(light_of(shots, 0) == 0, "and in a dark room it is out at once");
        last = lamp.sum();
    }
    check(steps >= 8 && steps <= 10, "over ten steps: " + std::to_string(steps));
}

// One after the other from the same place, each for a while
void test_many(int every, int flies) {
    ShotLights shots;
    const float one = 3 * lamp_at(0).sum();
    float least = 100, most = 0, last = 0, largest = 0;
    for (int step = 0; step < 200; step++) {
        for (int shot = 0; shot * every <= step; shot++) {
            if (step - shot * every < flies) shots.carry(-shot, lamp_at(static_cast<float>(step - shot * every) * 4), 0);
        }
        shots.step(1);
        const float lit = light_of(shots, 1);
        largest = std::max(largest, std::fabs(lit - last));
        last = lit;
        if (step > 100) least = std::min(least, lit), most = std::max(most, lit);
    }
    const std::string name = "a shot in every " + std::to_string(every) + " steps";
    check(most <= 1.5f * one + 1e-4f, name + " gives no more than one and a half: " + std::to_string(most / one));
    check(largest <= one / 4 + 1e-4f, name + " comes without a jump: " + std::to_string(largest / one));
    if (every < flies) check(least > 0.6f * most, name + " does not make a room blink: " + std::to_string(least / most));
}

void test_dark() {
    ShotLights shots;
    shots.carry(-1, lamp_at(0), 0);
    shots.step(1);
    check(light_of(shots, 0) == 0 && light_of(shots, 1) > 0, "one that the game lights by itself has nothing more in the dark");
    shots.step(0);
    check(shots.all().size() == 1, "while the game waits nothing goes out");
}

}  // namespace

int main() {
    test_one();
    test_many(40, 30);
    test_many(16, 30);
    test_many(8, 40);
    test_dark();
    return result();
}
