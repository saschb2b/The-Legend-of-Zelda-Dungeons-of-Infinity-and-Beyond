// What lies below water and the light on that (view/bed_pictures.h): it is painted in small steps, goes on at its other side, and turns in a loop.
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

#include "system_checks.h"
#include "view/bed_pictures.h"
#include "view/made_pictures.h"

using namespace beyond;

namespace {

constexpr int kSide = kPatternSide, kNet = kSide / 2;

struct Painted {
    Pixels picture;
    int steps = 0;
    float longest = 0, all = 0;
};

Painted paint() {
    BedPictures beds;
    Painted painted;
    while (const float took = beds.step()) {
        painted.steps++;
        painted.longest = std::max(painted.longest, took);
        painted.all += took;
    }
    painted.picture = beds.picture();
    return painted;
}

int read(const Pixels& picture, int x, int y, int channel) { return picture.rgba[static_cast<size_t>((y * picture.width + x) * 4 + channel)]; }
// One of the 36 pictures of the net, or the first one as it comes once more behind the last.
int light(const Pixels& picture, int number, int x, int y) {
    const int place = std::min(number / 3, BedPictures::kPlaces - 1), left = (place / 4 + 1) * kSide + place % 2 * kNet, top = place % 4 / 2 * kNet;
    return read(picture, left + x, top + y, number - 3 * place);
}

void test_steps(const Painted& painted) {
    check(painted.picture.width == BedPictures::kParts * kSide && painted.picture.height == kSide, "it is as large as its place");
    check(painted.steps > 500 && painted.longest <= 100, "no step is long: " + std::to_string(painted.steps) + ", the longest " + std::to_string(painted.longest));
}

void test_bed(const Pixels& picture) {
    // How far two rows or columns beside each other differ, and those at both ends, which lie beside each other when it goes on.
    const auto apart = [&](int one, int other, bool rows) {
        int sum = 0;
        for (int i = 0; i < kSide; i++) sum += std::abs(rows ? read(picture, i, one, 3) - read(picture, i, other, 3) : read(picture, one, i, 3) - read(picture, other, i, 3));
        return sum;
    };
    for (const bool rows : {false, true}) {
        int most = 0;
        for (int i = 0; i + 1 < kSide; i++) most = std::max(most, apart(i, i + 1, rows));
        check(apart(kSide - 1, 0, rows) <= most, rows ? "the bed goes on below itself" : "the bed goes on beside itself");
    }
    int stones = 0;
    double sum = 0;
    for (int y = 0; y < kSide; y++) {
        for (int x = 0; x < kSide; x++) {
            stones += read(picture, x, y, 1) > 128;
            sum += read(picture, x, y, 0);
        }
    }
    const double part = stones / static_cast<double>(kSide * kSide), mean = sum / (kSide * kSide) / 128;
    check(part > 0.15 && part < 0.6, "stones lie on the sand, and sand between them: " + std::to_string(part));
    check(mean > 0.8 && mean < 1.1, "it is about as light as a flat one: " + std::to_string(mean));
}

void test_net(const Pixels& picture) {
    bool ends_meet = true, is_even = true;
    int brightest = 0;
    for (int number = 0; number < BedPictures::kPictures; number++) {
        double sum = 0;
        for (int i = 0; i < kNet; i++) {
            ends_meet = ends_meet && light(picture, number, i, 0) == light(picture, number, i, kNet - 1) && light(picture, number, 0, i) == light(picture, number, kNet - 1, i);
            for (int x = 0; x < kNet; x++) {
                sum += light(picture, number, x, i);
                brightest = std::max(brightest, light(picture, number, x, i));
            }
        }
        is_even = is_even && std::fabs(sum / (kNet * kNet) / 64 - 1) < 0.02;
    }
    check(ends_meet, "a shader may read over the edge of the net");
    check(is_even, "waves throw the light together, but there is as much of it as without them");
    check(brightest > 160, "its lines are bright: " + std::to_string(brightest));
    // From one picture to the next it changes as much as over the end of the loop.
    const auto changes = [&](int one, int other) {
        double sum = 0;
        for (int y = 0; y < kNet; y++) {
            for (int x = 0; x < kNet; x++) sum += std::abs(light(picture, one, x, y) - light(picture, other, x, y));
        }
        return sum;
    };
    bool is_kept = true;
    for (int place = 0; place < BedPictures::kPlaces; place++) {
        const int next = place + 1 < BedPictures::kPlaces ? place + 1 : 0, left = (place / 4 + 1) * kSide + place % 2 * kNet, top = place % 4 / 2 * kNet;
        for (int y = 0; y < kNet; y++) {
            for (int x = 0; x < kNet; x++) is_kept = is_kept && read(picture, left + x, top + y, 3) == light(picture, 3 * next, x, y);
        }
    }
    check(is_kept, "each place has the first picture of the next one, and the last place that of the first");
    double most = 0;
    for (int number = 0; number + 1 < BedPictures::kPictures; number++) most = std::max(most, changes(number, number + 1));
    check(changes(BedPictures::kPictures - 1, 0) < most * 1.1, "the loop closes");
}

void test_plain() {
    Pixels picture = make_grain();
    const int left = kGrainWidth - BedPictures::kParts * kSide;
    check(read(picture, left, 9, 0) == 128 && read(picture, left, 9, 1) == 0, "before that there is flat sand");
    check(read(picture, left + kSide + 5, 7, 0) == 64 && read(picture, kGrainWidth - 1, kSide - 1, 3) == 64, "with the same light everywhere");
    bool stays = true;
    const Pixels again = make_grain();
    BedPictures::lay_plain(picture, left);
    stays = picture.rgba == again.rgba;
    check(stays, "and nothing else is touched");
}

}  // namespace

int main() {
    const Painted painted = paint();
    test_steps(painted);
    test_bed(painted.picture);
    test_net(painted.picture);
    test_plain();
    return result();
}
