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

    // Atmospheric CPU backdrop used by Prelude: fills bar with gold, animates rain/sheen while stalled, and stays still under reduced motion.
    Pixels scene{32, 24, std::vector<uint8_t>(32 * 24 * 4, 255)};
    for (size_t i = 0; i < scene.rgba.size(); i += 4) {
        scene.rgba[i + 0] = 24;
        scene.rgba[i + 1] = 44;
        scene.rgba[i + 2] = 64;
    }
    Pixels title{16, 8, std::vector<uint8_t>(16 * 8 * 4, 0)};
    for (size_t i = 0; i < title.rgba.size(); i += 4) {
        title.rgba[i + 0] = 244;
        title.rgba[i + 1] = 208;
        title.rgba[i + 2] = 96;
        title.rgba[i + 3] = 255;
    }
    FirstBackdrop backdrop;
    check(backdrop.prepare(640, 480, scene, title, false) && backdrop.ready(), "backdrop prepares on 640x480");
    check(backdrop.bar_x > 0 && backdrop.bar_x + backdrop.bar_w < 640 && backdrop.bar_y > 300 && backdrop.bar_y + backdrop.bar_h < 480,
          "progress bar lies cleanly in the lower band");
    backdrop.draw(1.0, 0.0, 1.0);
    const size_t sample = static_cast<size_t>(backdrop.bar_y + backdrop.bar_h / 2) * 640u + static_cast<size_t>(backdrop.bar_x + backdrop.bar_w / 4);
    const uint32_t empty_bar = backdrop.pixels[sample];
    backdrop.draw(1.0, 0.5, 1.0);
    const uint32_t filled_bar = backdrop.pixels[sample];
    const auto red = [](uint32_t c) { return (c >> 16) & 255; };
    const auto blue = [](uint32_t c) { return c & 255; };
    check(red(filled_bar) > red(empty_bar) + 100 && red(filled_bar) > blue(filled_bar) + 80, "progress bar fills with warm gold");
    const std::vector<uint32_t> frame_a = backdrop.pixels;
    backdrop.draw(1.8, 0.5, 1.0);
    check(backdrop.pixels != frame_a, "rain, torches and bar sheen keep moving even when progress pauses");

    FirstBackdrop calm_backdrop;
    check(calm_backdrop.prepare(640, 480, scene, title, true), "calm backdrop prepares");
    calm_backdrop.draw(1.0, 0.5, 1.0);
    const std::vector<uint32_t> calm_a = calm_backdrop.pixels;
    calm_backdrop.draw(2.0, 0.5, 1.0);
    check(calm_backdrop.pixels == calm_a, "reduced motion keeps the backdrop still when progress has not changed");
    return result();
}
