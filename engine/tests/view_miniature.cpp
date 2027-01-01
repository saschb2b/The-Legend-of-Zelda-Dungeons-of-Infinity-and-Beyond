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
    std::puts("3DS: both floors and wall tops fit, darkness, lamp falloff, clipping and shadows");
}
