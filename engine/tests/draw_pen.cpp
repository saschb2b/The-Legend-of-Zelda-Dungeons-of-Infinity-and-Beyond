// Draws lines with the pen (Drawing::pen) and looks at every pixel: how wide they are, their corners, and that nothing lies upon another.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "draw/drawing.h"
#include "draw_context.h"
#include "files.h"

using namespace beyond;

namespace {

constexpr int kWindow = 64;

struct Tester {
    Game game;
    Drawing draw;
    Failures failures;
    std::vector<uint8_t> pixels = std::vector<uint8_t>(4 * kWindow * kWindow);

    // Red on black. The answer is how red a pixel is, from 0 to 255.
    void begin(double alpha = 1) {
        draw.clear(0);
        draw.set_colour(255);
        draw.set_alpha(alpha);
    }
    void look() { draw.graphics.read(0, {0, 0, kWindow, kWindow}, pixels.data()); }
    int at(int x, int y) const { return pixels[static_cast<size_t>(4 * (y * kWindow + x))]; }
    int sum() const {
        int all = 0;
        for (size_t i = 0; i < pixels.size(); i += 4) all += pixels[i];
        return all;
    }
    void near(int found, int expected, int most, const std::string& what) {
        failures.check(std::abs(found - expected) <= most, what + ": " + std::to_string(found) + " instead of " + std::to_string(expected));
    }

    void try_square() {
        const std::vector<float> square = {10, 10, 50, 10, 50, 50, 10, 50, 10, 10};
        begin(0.5);
        draw.pen(square, 0, 0, 1, 1, 4);
        look();
        for (const int across : {8, 9, 10, 11}) {
            near(at(across, 30), 128, 2, "the left side");
            near(at(30, 40 + across), 128, 2, "the lower side");
            near(at(across, across), 128, 2, "a corner, which is no darker than the sides");
        }
        near(at(6, 30) + at(13, 30) + at(30, 30) + at(6, 6), 0, 0, "beside it");
        near(sum(), 4 * 40 * 4 * 128, 2000, "all of it, as much as its size");
        const std::vector<uint8_t> before = pixels;
        begin(0.5);
        draw.pen({0, 0, 0, 0, 20, 0, 40, 0, 40, 40, 0, 40, 0, 40, 0, 0}, 10, 10, 1, 1, 4);
        look();
        failures.check(pixels == before, "points that are there twice, or on the way, change nothing");
        begin(0.5);
        draw.pen({0, 0, 80, 0, 80, 40, 0, 40, 0, 0}, 50, 10, -0.5, 1, 4);
        look();
        failures.check(pixels == before, "mirrored and stretched, with sides as wide as before");
    }

    void try_thin() {
        begin();
        draw.pen({10, 20.5f, 50, 20.5f}, 0, 0, 1, 1, 1);
        look();
        near(at(30, 20), 255, 1, "a line of one pixel");
        near(at(30, 19) + at(30, 21), 0, 1, "beside it");
        begin();
        draw.pen({10, 20.5f, 50, 20.5f}, 0, 0, 1, 1, 0.25);
        look();
        near(at(30, 20), 64, 2, "one of a quarter is as wide, and faint");
        begin();
        draw.pen({10, 21, 50, 21}, 0, 0, 1, 1, 1);
        look();
        near(at(30, 20), at(30, 21), 1, "between two rows both are the same");
        begin();
        for (const std::vector<float>& few : {std::vector<float>{}, {20}, {20, 20}, {20, 20, 20, 20}, {20, 20, 20, 20, 20, 20}}) draw.pen(few, 0, 0, 1, 1, 5);
        look();
        near(sum(), 0, 0, "without a second point there is no line");
    }

    // A circle of short pieces: as much as its size, wherever one looks
    void try_circle() {
        std::vector<float> circle;
        for (int i = 0; i <= 48; i++) {
            const float angle = static_cast<float>(i % 48) * 6.2831853f / 48;
            circle.push_back(std::cos(angle));
            circle.push_back(std::sin(angle));
        }
        begin(0.5);
        draw.pen(circle, 32, 32, 20, 20, 3);
        look();
        near(sum(), static_cast<int>(6.2831853 * 20 * 3 * 128), 1200, "a circle");
        int most = 0;
        for (size_t i = 0; i < pixels.size(); i += 4) most = std::max(most, static_cast<int>(pixels[i]));
        near(most, 128, 2, "nothing lies upon another");
    }
};

}  // namespace

int main() {
    if (!test::open_context(kWindow, kWindow)) return 1;
    Tester tester;
    std::string error;
    if (!tester.draw.start(tester.game, test::find, error, false)) return std::fprintf(stderr, "%s\n", error.c_str()), 1;
    tester.draw.graphics.set_window(kWindow, kWindow);
    tester.try_square();
    tester.try_thin();
    tester.try_circle();
    tester.draw.stop();
    printf("%s, %d wrong\n", tester.failures.count ? "FAILED" : "good", tester.failures.count);
    return tester.failures.count ? 1 : 0;
}
