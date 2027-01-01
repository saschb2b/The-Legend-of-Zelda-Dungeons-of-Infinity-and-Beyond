#include "view/miniature.h"

#include <cassert>
#include <cstdio>

int main() {
    using Light = beyond::MiniatureLight;
    static_assert(Light::down(0, Light::kWall) >= 0);
    static_assert(Light::down(224, -Light::kLower) <= 224);
    static_assert(Light::down(8) - Light::down(0) == 7);
    static_assert(Light::down(0, Light::kWall) + 3 * 10 == Light::down(24));
    Light light;
    const auto middle = [&] { return light.light[28][32] & 255; };
    light.begin(1, false, false, 0);
    const auto before = middle();
    assert(before > (light.light[0][0] & 255));
    light.shade(126, 109, 9, 8, 64);
    assert(middle() < before);
    light.begin(1, false, true, 0);
    const auto dark = middle();
    assert(dark < before / 3);
    const auto corner = light.light[0][0];
    light.lamp(130, 114, 28, 255, 190, 110);
    assert(middle() == 255 && light.light[0][0] == corner);
    light.lamp(-1, -3, 10, 128, 0, 0);
    assert((light.light[0][0] & 255) > (corner & 255));
    light.shade(255, 223, 6, 8, 128);
    light.lamp(259, 231, 15, 130, 150, 195);
    light.begin(1, false, true, 0);
    assert(middle() == dark && light.light[0][0] == corner);
    light.begin(1, false, true, 10);
    assert(middle() > dark);
    const auto bright = middle();
    light.edges();
    assert(middle() == bright && (light.light[0][32] & 255) < bright / 2);
    assert(light.light[0][32] == light.light[55][32]);
    // A black to white boundary starts at the edge of cell 1. Sample at pixel centres and clamp the ends.
    for (auto& row : light.light) {
        row[0] = 0xff000000;
        for (int x = 1; x < Light::kAcross; ++x) row[x] = 0xffffffff;
    }
    uint32_t line[Light::kWidth];
    for (auto& pixel : line) pixel = 0x7affffff;
    light.illuminate(0, line);
    assert(line[0] == 0x7a000000 && line[1] == line[0]);
    assert(line[2] == 0x7a1f1f1f && line[3] == 0x7a5f5f5f && line[4] == 0x7a9f9f9f && line[5] == 0x7adfdfdf);
    assert(line[6] == 0x7affffff && line[Light::kWidth - 1] == 0x7affffff);
    for (auto& pixel : light.light[Light::kDown - 1]) pixel = 0xff0080ff;
    for (auto& pixel : line) pixel = 0x55808080;
    light.illuminate(Light::kHeight - 1, line);
    for (auto pixel : line) assert(pixel == 0x55004080);
    std::puts("3DS: floor and wall positions, lamp falloff, clipping, shadows and bilinear light");
}
