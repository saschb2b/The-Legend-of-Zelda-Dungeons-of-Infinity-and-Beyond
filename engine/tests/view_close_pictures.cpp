// The pictures of what a ground is made of, for an eye close to it (view/close_pictures.h). Without a window.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "core/stopwatch.h"
#include "system_checks.h"
#include "view/close_pictures.h"

using namespace beyond;

namespace {

constexpr int kSide = ClosePicture::kSide;

int at(const Pixels& picture, int x, int y, int channel) {
    return picture.rgba[static_cast<size_t>(((y & (kSide - 1)) * kSide + (x & (kSide - 1))) * 4 + channel)];
}

void test_picture(ClosePicture::Matter matter, const char* name) {
    ClosePicture painting(matter);
    int steps = 0;
    double longest = 0, all = 0, said = 0;
    for (;; steps++) {
        const double begun = Stopwatch::now();
        const float takes = painting.step();
        const double took = Stopwatch::now() - begun;
        if (takes <= 0) break;
        longest = std::max(longest, took), all += took, said += static_cast<double>(takes) / 1e6;
    }
    const Pixels& picture = painting.picture();
    std::printf("%s: %d steps, %.1f ms (it says %.1f), the longest one %.1f ms\n", name, steps, all * 1000, said * 1000, longest * 1000);
    check(steps > 8, "it is painted in short steps");
    check(picture.width == kSide && picture.height == kSide, "it has the size that its shader knows");

    double tone = 0, right = 0, down = 0, seam = 0, inside = 0;
    int lively = 0, other = 0;
    for (int y = 0; y < kSide; y++) {
        for (int x = 0; x < kSide; x++) {
            right += at(picture, x, y, 0) - 127.5, down += at(picture, x, y, 1) - 127.5, tone += at(picture, x, y, 2);
            lively += std::abs(at(picture, x, y, 0) - 128) > 12 || std::abs(at(picture, x, y, 1) - 128) > 12;
            other += at(picture, x, y, 3) > 128;
        }
        // From its last column to the first one it goes on like anywhere else.
        seam += std::abs(at(picture, kSide - 1, y, 2) - at(picture, 0, y, 2)), inside += std::abs(at(picture, kSide / 2, y, 2) - at(picture, kSide / 2 + 1, y, 2));
    }
    constexpr double kAll = kSide * kSide;
    std::printf("tone %.1f, falls %.2f %.2f, %.0f %% of it lively, %.1f %% something else, seam %.1f and %.1f\n", tone / kAll, right / kAll, down / kAll, 100 * lively / kAll, 100 * other / kAll, seam / kSide, inside / kSide);
    check(std::fabs(tone / kAll - 127.5) < 3, "a floor gets neither lighter nor darker from it");
    check(std::fabs(right / kAll) < 1.5 && std::fabs(down / kAll) < 1.5, "and does not lean");
    check(lively > kAll / 4, "it has something to show everywhere");
    check(other > 0 && other < kAll / 4, "a little of it is something else");
    check(seam < 2 * inside + 2 * kSide, "it goes on past its edges");
}

}  // namespace

int main() {
    test_picture(ClosePicture::kSoil, "soil");
    test_picture(ClosePicture::kStone, "stone");
    test_picture(ClosePicture::kSnow, "snow");
    test_picture(ClosePicture::kSand, "sand");
    return result();
}
