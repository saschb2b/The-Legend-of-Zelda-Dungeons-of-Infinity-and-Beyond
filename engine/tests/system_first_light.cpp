// The light before OpenGL: a small rectangle in the middle even on a large display.
#include <algorithm>

#include "system/first_window.h"
#include "system_checks.h"

using namespace beyond;

int main() {
    FirstLight light;
    for (const int width : {800, 1280, 3840}) {
        const int height = width * 3 / 4;
        light.draw(width, height, 0, 0);
        const auto middle = [&](int x) { return light.pixels[static_cast<size_t>(light.height / 2 * light.width + light.width / 2 + x)]; };
        const uint32_t first = middle(0);
        check(first == 0xf8d060 && middle(width / 10) == 0, "a gold diamond alone at first");
        light.draw(width, height, 170.0 / 120, 0.25);
        check(middle(0) > 0 && middle(0) < first, "the middle breathes");
        light.draw(width, height, 3, 0.25);
        const uint32_t track = middle(width / 10);
        light.draw(width, height, 3, 1);
        check(track > 0 && middle(width / 10) > track, "the light follows its track");
        check(std::equal(light.pixels.begin(), light.pixels.end(), light.pixels.rbegin()), "the two sides match");
        check(light.pixels.front() == 0 && middle(light.width / 2 - 1) == 0, "the edges are black");
    }
    return result();
}
