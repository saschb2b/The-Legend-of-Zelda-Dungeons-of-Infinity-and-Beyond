// Sheets that lie still while the camera goes on, and when each of them is painted anew (view/sheet_way.h).
#include <algorithm>
#include <cmath>
#include <vector>

#include "system_checks.h"
#include "view/chance.h"
#include "view/sheet_way.h"

using namespace beyond;

namespace {

constexpr SheetWay::Slack kDown{8, 12};
constexpr float kBack = 2;

struct Walk {
    int most = 0, painted = 0, late = 0;  // in a picture, all together, and so many that the camera had gone past already
    float way = 0;
};

// As Structure does it: what the camera has gone past at once, then those that are due.
Walk walk(int sheets, const std::vector<float>& steps) {
    SheetWay way;
    std::vector<float> begins(static_cast<size_t>(sheets));  // all of them were painted while it stood still
    Walk walk;
    float at = 0;
    for (const float step : steps) {
        at += step;
        way.go_to(std::floor(at / 2) * 2, kDown);
        int painted = 0;
        for (float& one : begins) if (way.is_past(one)) one = way.begin(kBack), painted++, walk.late++;
        std::vector<float> ends;
        for (const float one : begins) ends.push_back(way.lasts(one));
        for (const int due = sheets_due(ends.data(), sheets); painted < due; painted++) {
            *std::min_element(begins.begin(), begins.end(), [&](float a, float b) { return way.lasts(a) < way.lasts(b); }) = way.begin(kBack);
        }
        for (const float one : begins) check(!way.is_past(one), "the camera never sees the end of a sheet");
        walk.most = std::max(walk.most, painted);
        walk.painted += painted;
        walk.way += std::fabs(step);
    }
    return walk;
}

// He walks with a pixel and a half for each step, and a slow device draws every second one of them.
void test_walks() {
    for (const float speed : {1.0f, 1.5f, 3.0f}) {
        for (const bool up : {false, true}) {
            const Walk far = walk(5, std::vector<float>(400, up ? -speed : speed));
            check(far.most <= 2 && far.late == 0, "however he walks no picture has more than two of five sheets to paint");
            check(static_cast<float>(far.painted) <= 5 * (far.way / 14 + 1), "and all of them together are not much more work than all at once");
        }
    }
    check(walk(4, std::vector<float>(400, 1.5f)).most == 1, "with enough pictures it is one of them");
}

void test_turns() {
    std::vector<float> steps;
    for (int i = 0; i < 300; i++) {
        const float speed = static_cast<float>(static_cast<int>(chance(i, 1, 5) * 3) - 1) * 1.5f;
        for (int k = 0; k < 4 + static_cast<int>(chance(i, 2, 5) * 30); k++) steps.push_back(speed);
    }
    const Walk about = walk(5, steps);
    check(about.most <= 2, "whoever turns round all the time has no more of them");
    check(walk(6, std::vector<float>(100, 0.0f)).painted == 0, "nothing is painted while the camera stands still");
}

void test_due() {
    float far[] = {30, 20, 40};
    check(sheets_due(far, 3) == 0 && far[0] == 20, "they wait as long as they can");
    float near[] = {2, 2.5f, 1.2f};
    check(sheets_due(near, 3) == 1, "then one comes in each picture");
    float late[] = {0.5f, 0.5f, 5};
    check(sheets_due(late, 3) == 2, "or more, if there is no other way");
    check(sheets_due(nullptr, 0) == 0, "without any nothing is due");
}

// The canvas of the water, which is painted in three parts (Water::begin). Every third picture has something else to do.
struct Shore {
    int most = 0, painted = 0, together = 0;  // parts in a picture, all of them, and how many came where there was something else
};
Shore go_beside_water(const std::vector<float>& steps) {
    constexpr SheetWay::Slack kSlack{16, 16};
    constexpr int kParts = 3;
    SheetWay way;
    float at = 0, now = 0, next = 0;
    int done = 0, picture = 0;
    Shore shore;
    for (const float step : steps) {
        at += step;
        way.go_to(std::floor(at / 2) * 2, kSlack);
        if (way.is_past(next)) done = 0;
        const bool is_late = way.is_past(now), is_busy = picture++ % 3 == 0;
        if (done == 0 && !is_late && way.lasts(now) > 4) continue;
        if (done == 0) next = way.begin(std::fabs(way.speed) > 3 ? 4 : 10);
        const int due = is_late ? kParts - done : parts_due(kParts - done, way.lasts(now), is_busy);
        done += due;
        if (done == kParts) now = next, done = 0;
        check(!way.is_past(now) && std::fmod(now, 2.0f) == 0, "the camera never sees the end of the water's canvas");
        shore.most = std::max(shore.most, due);
        shore.painted += due;
        shore.together += is_busy ? due : 0;
    }
    return shore;
}

void test_parts() {
    check(parts_due(3, 1000, false) == 1 && parts_due(3, 1000, true) == 0, "a part comes in each picture, unless that has something else to do");
    check(parts_due(3, 0.5f, true) == 2 && parts_due(2, 0.5f, true) == 1 && parts_due(1, 0.5f, true) == 0, "with little time it comes all the same");
    for (const float speed : {1.0f, 1.5f, 4.0f}) {
        for (const float way : {1.0f, -1.0f}) {
            const Shore shore = go_beside_water(std::vector<float>(400, speed * way));
            check(shore.most == 1 && shore.together == 0, "whoever walks, and the way from room to room, has one part in a picture that has nothing else to do");
            check(static_cast<float>(shore.painted) <= 3 * (400 * speed / 14 + 1), "and all of them are not more work than a whole one every fourteen pixels");
        }
    }
    check(go_beside_water(std::vector<float>(400, 8)).most == 2, "the fastest way needs two of them in some pictures");
    std::vector<float> steps;
    for (int i = 0; i < 300; i++) steps.insert(steps.end(), 3 + static_cast<size_t>(chance(i, 3, 5) * 30), i % 2 ? 1.5f : -1.5f);
    check(go_beside_water(steps).most <= 2, "whoever turns round all the time never needs all three at once");
}

}  // namespace

int main() {
    test_parts();
    test_due();
    test_walks();
    test_turns();
    return result();
}
