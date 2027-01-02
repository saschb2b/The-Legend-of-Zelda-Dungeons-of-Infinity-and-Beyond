// No game assets or device. Exercise both processor choices and the two native pixel layouts.
#include "../../platforms/3ds/audio.h"
#include "../../platforms/3ds/panel.h"

#include <cassert>
#include <cstdio>
#include <vector>

#include "core/png.h"

using namespace beyond::ctr;

namespace {

void frame(const char* name, const Panel& pixels) {
    beyond::Pixels image{kBottom, kHeight, {}};
    for (uint32_t pixel : pixels) {
        for (int shift : {24, 16, 8, 0}) image.rgba.push_back(static_cast<uint8_t>(pixel >> shift));
    }
    const auto png = beyond::write_png(image);
    FILE* file = std::fopen(name, "wb");
    assert(file && std::fwrite(png.data(), 1, png.size(), file) == png.size());
    assert(std::fclose(file) == 0);
}

}  // namespace

int main(int count, char** paths) {
    std::vector<int> tried;
    for (bool allowed : {false, true}) {
        tried.clear();
        const int chosen = start_thread(true, 1, [&](int cpu) {
            tried.push_back(cpu);
            return allowed || cpu == 0 ? 123 : 0;
        });
        assert(chosen == 123 && tried.front() == 2 && tried.size() == (allowed ? 1 : 2));
        if (!allowed) assert(tried.back() == 0);
    }
    assert(start_thread(true, 1, [](int) { return 0; }) == 0);
    assert(start_thread(false, 1, [](int cpu) { return cpu; }) == 1);

    Stylus pen;
    int tap_x = 0, tap_y = 0;
    const auto down = [&](int x, int y) { return pen.sample(true, x, y, tap_x, tap_y); };
    const auto up = [&] { return pen.sample(false, 0, 0, tap_x, tap_y); };
    assert(!down(60, 42) && !up());  // held before the companion appeared
    assert(!down(0, 0) && !down(4, 5) && up() && tap_x == 4 && tap_y == 5);
    assert(!up() && tap_x == -1 && tap_y == -1);
    assert(!down(319, 239) && up() && tap_x == 319 && tap_y == 239);
    assert(!down(320, 239) && !up() && !down(5, 240) && !up());
    assert(!down(140, 50) && !down(149, 51) && !down(140, 50) && !up());  // drag and return
    assert(!down(118, 195));
    pen.cancel();
    assert(!down(118, 195) && !up());
    assert(!down(118, 195) && up() && tap_x == 118 && tap_y == 195);

    static uint32_t source[kHeight][kTop + 1], rotated[kTop * kHeight];
    for (int y = 0; y < kHeight; ++y) {
        for (int x = 0; x < kTop; ++x) source[y][x] = static_cast<uint32_t>(y * kTop + x);
    }
    rotate(rotated, source[0], kTop, kTop + 1);
    for (int y = 0; y < kHeight; ++y) {
        for (int x = 0; x < kTop; ++x) assert(rotated[x * kHeight + kHeight - 1 - y] == source[y][x]);
    }
    source[0][0] = 0xff634221;
    source[kHeight - 1][kTop - 1] = 0x3c0462bc;
    rotate<true>(rotated, source[0], kTop, kTop + 1);
    assert(rotated[kHeight - 1] == 0x214263ff);
    assert(rotated[(kTop - 1) * kHeight] == 0xbc62043c);
    PanelClock clock;
    assert(clock.advance(2) == PanelClock::kHide);
    assert(clock.advance(2) == PanelClock::kUpdate);
    for (int i = 0; i < 5; ++i) assert(clock.advance(2) == PanelClock::kKeep);
    assert(clock.advance(2) == PanelClock::kUpdate);
    assert(clock.advance(3) == PanelClock::kHide);
    assert(clock.advance(3) == PanelClock::kUpdate);
    assert(clock.advance(-1) == PanelClock::kHide);

    Status status{128, 128, 16, 3, 2184};
    Panel seen{}, without{};
    Explored map{};
    draw_panel(seen, map, status);
    draw_panel(without, map, {-1, -1, 16, 3, 2184});
    assert(seen == without);  // no mark on an unexplored pixel
    for (int room : {0, 1, 4, 6, 7, 8, 9, 12, 13, 16, 17, 18, 19, 20, 21, 24}) {
        for (int j = 0; j < 46; ++j) {
            for (int i = 0; i < 46; ++i) {
                const size_t p = static_cast<size_t>(4 * ((room / 5 * 48 + 8 + j) * kMap + room % 5 * 48 + 8 + i));
                const bool wall = ((i < 4 || i > 41) && (j < 18 || j > 27)) || ((j < 4 || j > 41) && (i < 18 || i > 27));
                map[p + 1] = wall ? 85 : 60;
                map[p + 2] = wall ? 130 : 90;
                map[p + 3] = 255;
            }
        }
    }
    draw_panel(seen, map, status);
    assert(seen[120 * kBottom + 120] == 0xfff0caff);
    draw_panel(without, map, {-1, -1, 16, 3, 2184});
    assert(without[120 * kBottom + 120] == 0x003c5aff);
    for (int x : {0, 255}) {
        for (int y : {0, 255}) {
            map[static_cast<size_t>((y * kMap + x) * 4 + 3)] = 255;
            draw_panel(without, map, {x, y, 16, 3, 2184});
            const int where = (kInset + y * kSide / kMap) * kBottom + kInset + x * kSide / kMap;
            assert(without[static_cast<size_t>(where)] == 0xfff0caff);
        }
    }
    PanelPicture picture;
    Panel cached{};
    status.texture = 1;
    for (int x : {0, 1, 140, 128, -1, 255}) {
        for (int y : {0, 1, 84, 128, -1, 255}) {
            status.x = x;
            status.y = y;
            assert(picture.update(cached, map, status));
            assert(!picture.update(cached, map, status));
            draw_panel(without, map, status);
            assert(cached == without);
        }
    }
    ++status.keys;
    assert(picture.update(cached, map, status));
    draw_panel(without, map, status);
    assert(cached == without);
    picture.reset();
    assert(picture.update(cached, map, status));
    ++status.texture;
    map[3] = 0;
    assert(picture.update(cached, map, status));
    draw_panel(without, map, status);
    assert(cached == without);
    if (count == 3) {
        clear_panel(without);
        frame(paths[1], without);
        frame(paths[2], seen);
    }
    std::puts("New 3DS layout and processor fallback passed (synthetic)");
}
