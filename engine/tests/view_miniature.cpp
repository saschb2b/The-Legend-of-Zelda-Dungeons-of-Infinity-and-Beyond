#include "view/miniature.h"

#include <cassert>
#include <cmath>
#include <cstdio>

#include "view/camera.h"

#if defined(__3DS__)
#include "view/hd_view.h"
#include "world/world.h"

namespace beyond {
struct Engine {};  // No library calls in this room.
}

namespace {
bool fixed_view() {
    using namespace beyond;
    Game game;
    game.objects.emplace_back().name = "oCamera";
    game.objects.emplace_back().name = "oLink";
    Drawing drawing;
    Memory memory;
    Engine engine;
    Scripts scripts(memory, engine);
    World world(game, memory, scripts, drawing);
    scripts.load(game);
    scripts.set_instances(world);
    Picture picture(world, scripts, drawing);
    const auto view = std::make_unique<HdView>(world, drawing, picture);
    // An old options file or a test command might still ask for the flat view.
    scripts.globals().set("NovaHDView", 0);
    scripts.globals().set("NovaHDQuality", 4);
    if (view->wanted_quality() != 1 + static_cast<int>(Quality::kSmallest) || view->wants_rooms()) return false;
    world.create(0, 0, 0, 0);
    scripts.globals().set("CurrentRoomIndex", 0);
    if (!view->wants_rooms()) return false;
    view->show_kinds(true);
    if (picture.other.self != view.get()) return false;
    view->show_kinds(false);
    scripts.globals().set("CurrentRoomIndex", -1);
    return !view->wants_rooms();
}
}  // namespace
#endif

int main() {
#if defined(__3DS__)
    if (!fixed_view()) return 1;
#endif
    using Light = beyond::MiniatureLight;
    Light light;
    for (double rim : {0.0, 0.6, 1.0}) {
        beyond::TiltedCamera camera;
        camera.aim(rim);
        light.aim(camera);
        for (int y = 0; y <= 224; y += 8) {
            const auto point = camera.project(215, y, 0);
            const float scale = light.width_at(static_cast<float>(point.y));
            assert(std::fabs(point.x - (128 + 87 * scale)) < 0.001);
        }
        // A straight room gets wider towards us, while the feet in the middle stay where the eye says.
        int last = 0;
        for (int row : {20, 112, 204}) {
            uint32_t line[Light::kWidth];
            for (int x = 0; x < Light::kWidth; ++x) line[x] = x >= 44 && x < 212 ? 0xffffffffu : 0xff000000u;
            light.project(row, line);
            int wide = 0;
            for (auto pixel : line) wide += (pixel & 255) > 127;
            assert(wide > last && line[128] == 0xffffffffu && line[0] == 0xff000000u);
            last = wide;
        }
    }
    const auto middle = [&] { return light.light[28][32] & 255; };
    light.begin(0, true, false, 0);
    const auto rain = middle();
    light.begin(0, true, false, 0, 1);
    assert(middle() > rain);
    light.begin(0, true, false, 0, 0);
    assert(middle() == rain);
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
    for (auto& pixel : line) pixel = 0x7a808080;
    light.illuminate(0, line);
    assert(line[0] == 0x7a000000 && line[1] == line[0]);
    assert(line[2] == 0x7a1f1f1f && line[3] == 0x7a5f5f5f && line[4] == 0x7a9f9f9f && line[5] == 0x7adfdfdf);
    assert(line[6] == 0x7affffff && line[Light::kWidth - 1] == 0x7affffff);
    for (auto& pixel : light.light[Light::kDown - 1]) pixel = 0xff0080ff;
    for (auto& pixel : line) pixel = 0x55808080;
    light.illuminate(Light::kHeight - 1, line);
    for (auto pixel : line) assert(pixel == 0x550080ff);
    for (auto& pixel : line) pixel = 0x7affffff;
    light.illuminate(Light::kHeight - 1, line);
    for (auto pixel : line) assert(pixel == 0x7a00ffff);

    // Padded wings extend the radial vignette, edge fade and edge lamps seamlessly across x=0 and x=256.
    light.begin(9, false, false, 0);
    light.lamp(4, 112, 48, 220, 170, 110);
    light.lamp(252, 112, 48, 220, 170, 110);
    light.edges();
    assert((light.wings[0][28][Light::kPadCols - 1] & 255) > (light.wings[0][28][0] & 255));
    assert((light.wings[1][28][0] & 255) > (light.wings[1][28][Light::kPadCols - 1] & 255));
    assert(light.wings[0][0][Light::kPadCols - 1] == light.wings[0][Light::kDown - 1][Light::kPadCols - 1]);
    // Bilinear sample() stays continuous across x=0 and x=256.
    const auto chan = [](uint32_t c, int s) { return static_cast<int>((c >> s) & 255u); };
    for (float edge_x : {0.0f, 256.0f}) {
        const uint32_t a = light.sample(edge_x - 0.5f, 112.0f);
        const uint32_t b = light.sample(edge_x + 0.5f, 112.0f);
        for (int s : {0, 8, 16}) assert(std::abs(chan(a, s) - chan(b, s)) <= 4);
    }
    // Unclamped margin projection samples real geometry past [0, 256) when width_at(row) < 1.
    beyond::TiltedCamera cam;
    cam.aim(1.0);
    light.aim(cam);
    uint32_t padded[Light::kTotalWidth];
    for (int x = 0; x < Light::kTotalWidth; ++x) {
        padded[x] = x < Light::kPad ? 0xff112233u : x >= Light::kPad + Light::kWidth ? 0xff445566u : 0xff778899u;
    }
    uint32_t projected[Light::kWidth]{};
    light.project(40, padded, Light::kPad, projected);
    assert(projected[0] == 0xff112233u && projected[Light::kWidth - 1] == 0xff445566u && projected[128] == 0xff778899u);

    // Balanced vignette avoids crushing red/green into electric blue on Water Temple side walls,
    // and winter/house overrides select distinct mood lighting.
    light.begin(9, false, false, 0);
    const uint32_t wt_mid = light.light[28][32], wt_side = light.light[28][0];
    assert(chan(wt_mid, 0) >= 114 && chan(wt_mid, 0) <= 134);
    assert(chan(wt_side, 0) > 64 && std::abs(chan(wt_side, 16) - chan(wt_side, 0)) < 24);
    light.begin(6, false, false, 0, 0, false, false);
    const uint32_t village_day = light.light[28][32];
    light.begin(6, false, false, 0, 0, true, false);
    const uint32_t village_snow = light.light[28][32];
    light.begin(6, false, false, 0, 0, false, true);
    const uint32_t village_house = light.light[28][32];
    assert(village_snow != village_day && village_house != village_day);
    std::puts("3DS: desktop lens, room perspective, lamp falloff, clipping, shadows, margins and bilinear light");
}
