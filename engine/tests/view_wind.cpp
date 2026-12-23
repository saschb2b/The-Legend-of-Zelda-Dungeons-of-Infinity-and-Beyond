// The common wind of the HD-2D view (view/wind.h).
#include <algorithm>
#include <cmath>

#include "system_checks.h"
#include "view/wind.h"

using namespace beyond;

namespace {

constexpr float kWide = 256, kSecond = 60;

void test_gusts() {
    float highest = 0, lowest = 1, last = Wind::gust(0, 0, 0);
    double sum = 0;
    int gusts = 0, longest = 0, here = 0;
    constexpr int kSteps = 60 * 60 * 5;
    float quickest = 0, slowest = 0;
    bool jumps = false;
    for (int step = 1; step < kSteps; step++) {
        const float now = Wind::gust(0, 0, static_cast<float>(step));
        jumps = jumps || std::fabs(now - last) > 0.04f;
        quickest = std::max(quickest, now - last);
        slowest = std::max(slowest, last - now);
        highest = std::max(highest, now);
        lowest = std::min(lowest, now);
        sum += now;
        here = now > 0.4f ? here + 1 : 0;
        if (here == 1) gusts++;
        longest = std::max(longest, here);
        last = now;
    }
    check(lowest >= 0 && lowest < 0.01f && highest > 0.95f && highest <= 1, "there are lulls and strong gusts");
    check(!jumps, "it never starts or ends at once");
    check(quickest > 1.6f * slowest, "a gust comes quicker than it goes");
    check(std::fabs(Wind::gust(700, 300, 0) - Wind::gust(700, 300, 100000)) < 0.03f, "it goes on where the time of the view begins anew");
    check(sum / kSteps > 0.25 && sum / kSteps < 0.45, "mostly it blows a little");
    check(gusts > 5 * 6 && gusts < 5 * 15 && longest < 5 * kSecond, "some ten gusts come in a minute, none longer than five seconds");
}

void test_ways() {
    // What blows in the east now blows in the west a moment later.
    float most = 0;
    for (float time = 0; time < 3000; time += 7) {
        const float east = Wind::gust(kWide, 100, time), west = Wind::gust(0, 100, time + kWide * -Wind::kAcross / Wind::kPace);
        most = std::max(most, std::fabs(east - west));
    }
    check(most < 0.35f, "a gust crosses the picture in about a second and a half, and changes a little on its way");
    check(std::fabs(std::hypot(Wind::kAcross, Wind::kDown) - 1) < 0.001f, "its direction is one long");
}

}  // namespace

int main() {
    test_gusts();
    test_ways();
    return result();
}
