// The rows in which what stands in a room is drawn (view/rows.h). A camera on its way from one room to the next stands on any fraction of a pixel, and
// at one place in 250 the picture once was never finished.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <random>

#include "system_checks.h"
#include "view/camera.h"
#include "view/cells.h"
#include "view/rows.h"

using namespace beyond;

namespace {

constexpr int kHighs[] = {0, kTile, 32, 64};  // all at once, every row of tiles, and what is blurred alike

// Whether the rows of a stretch are all of it, one after the other, and each ends where it should. Leaves the program if there is no end to them.
bool are_right(double from, double to, int high, double first) {
    int count = 0;
    double last = from;
    bool right = true;
    each_row(from, to, high, first, [&](double row_from, double row_to) {
        if (++count > 1000) {
            std::printf("The rows from %.17g to %.17g, each %d high, have no end\n", from, to, high);
            std::exit(1);
        }
        right = right && row_from == last && row_to > row_from && (row_to == to || (high > 0 && std::fmod(row_to, high) == 0));
        right = right && (high == 0 || row_to - std::max(row_from, std::min(first, row_to)) <= high);
        last = row_to;
    });
    return right && last == (from < to ? to : from) && (count > 0) == (from < to);
}

// The stretches that Standing::draw_scenery and what it calls divide, for a camera at one place
bool are_right_for(const TiltedCamera& camera) {
    const double first = camera.north() - 32, from = first - Props::kDeepest, to = camera.south() + 96;
    return std::all_of(std::begin(kHighs), std::end(kHighs), [&](int high) {
        return are_right(from, to, high, first) && are_right(from, to, high, from) && are_right(std::max(from, 1000.0), to, high, first) &&
               are_right(from, std::min(to, 1000.25), high, first);
    });
}

void test_camera() {
    bool halves = true, glides = true, rises = true;
    TiltedCamera camera;
    // Over some rows of tiles, in steps that a number can hold as they are, and in those of an easing, which it cannot
    for (int step = 0; step < 3 * kTile * 256; step++) {
        camera.y = 900 + step / 256.0;
        halves = are_right_for(camera) && halves;
    }
    for (int step = 0; step <= 20000; step++) {
        camera.y = 1200 - 240 * TiltedCamera::passage(step / 20000.0);
        glides = are_right_for(camera) && glides;
    }
    double rim = 0;
    for (int step = 0; step < 20000; step++) {
        rim += ((step / 100 % 2 ? 0.0 : 1.0) - rim) * 0.15;
        camera.aim(rim);
        camera.y = 1200 - 0.013 * step;
        rises = are_right_for(camera) && rises;
    }
    check(halves, "at every 256th of a pixel the rows are all of the stretch, without a gap");
    check(glides, "and on the way from room to room");
    check(rises, "and where the camera is lifted at the end of a room");
}

void test_any() {
    std::mt19937 random(1);
    std::uniform_real_distribution<double> place(-500, 3000), long_(0, 700);
    bool anywhere = true, beside = true;
    for (int i = 0; i < 300000; i++) {
        const double from = place(random), to = from + long_(random);
        for (const int high : kHighs) anywhere = are_right(from, to, high, from) && are_right(from, to, high, from + long_(random) - 100) && anywhere;
    }
    // The numbers right beside the end of a row, and stretches as short as there are
    for (int row = -100; row < 400; row++) {
        for (const int high : {8, 32, 64}) {
            const double at = row * high, before = std::nextafter(at, -1e9), after = std::nextafter(at, 1e9);
            for (const double from : {before, at, after}) {
                beside = are_right(from, from + 40, high, from) && are_right(from, after, high, from) && are_right(from, std::nextafter(from, 1e9), high, from) && beside;
            }
        }
    }
    check(anywhere, "wherever a stretch begins and ends");
    check(beside, "and right beside the end of a row");
    check(are_right(5, 5, kTile, 5) && are_right(5, 4, kTile, 5) && are_right(5, 4, 0, 5), "nothing has no rows");
}

}  // namespace

int main() {
    test_camera();
    test_any();
    return result();
}
