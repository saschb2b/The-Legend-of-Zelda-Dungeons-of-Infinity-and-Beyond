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

}  // namespace

int main() {
    test_due();
    test_walks();
    test_turns();
    return result();
}
