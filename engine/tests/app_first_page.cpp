// Looks at the first page.
//
//   test_app_first_page                                     where everything lies in windows of all sizes, without a window
//   test_app_first_page PACK OUT.png WxH LEFT:TOP:RIGHT:BOTTOM PROGRESS SECONDS LINE DETAIL [HOW [LANGUAGE]]
//   test_app_first_page PACK OUT.png WxH light SECONDS WORD [PART [LANGUAGE]]
//
// The second draws it into a picture as it looks after some seconds. LEFT to BOTTOM are pixels that a notch covers. HOW is `stands`
// when nothing goes on without the player, `done` when the game is there, or a number for how dark it is behind the name already.
// The third is the light that waits (app/waiting_light.h). PART, from 0 to 1, is how far its line has grown.
#define SDL_MAIN_HANDLED  // a plain main(), also on Windows
#include <SDL.h>

#include <chrono>
#include <cstdlib>
#include <cstring>

#include "app/first_page.h"
#include "app/scene_fires.h"
#include "app/screen.h"
#include "app/shrink.h"
#include "app/waiting_light.h"
#include "system/real_files.h"
#include "tests/no_window.h"
#include "tests/system_checks.h"

using namespace beyond;

namespace {

constexpr Size kScene = {1440, 654}, kTitle = {1200, 546};

bool holds(const Area& outer, const Area& inner) {
    return inner.x >= outer.x && inner.y >= outer.y && inner.x + inner.width <= outer.x + outer.width && inner.y + inner.height <= outer.y + outer.height;
}

void check_layout(Size window, const Area& safe) {
    const PageLayout layout = lay_out_page(window, safe, kScene, kTitle);
    const std::string where = std::to_string(window.width) + "x" + std::to_string(window.height) + " from " + std::to_string(safe.x) + ", " + std::to_string(safe.y);
    const float right = layout.scene_x + kScene.width * layout.scene_scale, bottom = layout.scene_y + kScene.height * layout.scene_scale;
    check(layout.scene_x <= 0 && layout.scene_y <= 0.01f && right >= static_cast<float>(window.width) - 0.5f && bottom >= static_cast<float>(window.height) - 0.5f,
          where + ": the picture covers the window");
    for (const auto& fire : kSceneFires) {
        const float x = (layout.scene_x + fire[0] * kScene.width * layout.scene_scale) / static_cast<float>(window.width);
        const float y = (layout.scene_y + fire[1] * kScene.height * layout.scene_scale) / static_cast<float>(window.height);
        check(x > 0.35f && x < 0.65f && y > 0.2f && y < 0.4f, where + ": the torches at the end of the way are in sight");
    }
    check(holds(safe, layout.title), where + ": the name is in the safe part");
    // The game's title goes on with it, and has the whole window for its picture.
    const Area whole = lay_out_page(window, {0, 0, window.width, window.height}, kScene, kTitle).title;
    check(whole.x == layout.title.x && whole.y == layout.title.y && whole.width == layout.title.width, where + ": and stands where it does without a notch");
    check(holds(safe, layout.bar) && layout.bar.height >= 4, where + ": the bar too");
    const Area column = {layout.middle - layout.column / 2, layout.bar.y, layout.column, layout.bar.height};
    check(holds(safe, column), where + ": the text too");
    // Two lines above the bar and two below it, as in the longest messages.
    const int lines = 2 * PageLetters::kLineHeight * layout.line_scale, details = 2 * PageLetters::kLineHeight * layout.detail_scale;
    const int above = layout.bar.y - layout.gap - lines, below = layout.bar.y + layout.bar.height + layout.gap + details;
    check(above - std::max(0, below - layout.bottom) >= layout.title.y + layout.title.height, where + ": the longest text ends below the name");
    check(layout.bottom <= safe.y + safe.height, where + ": and above the lower edge");
}

void check_shrink() {
    Pixels picture{300, 200, std::vector<uint8_t>(300 * 200 * 4)};
    for (size_t i = 0; i < picture.rgba.size(); i++) picture.rgba[i] = static_cast<uint8_t>(i % 4 == 0 ? i / 4 % 300 / 2 : i % 4 == 1 ? i / 1200 : 200);
    for (const Size size : {Size{300, 200}, Size{299, 199}, Size{151, 87}, Size{40, 20}, Size{3, 2}, Size{1, 1}}) {
        const Pixels small = shrink(picture, size.width, size.height);
        const std::string what = std::to_string(size.width) + "x" + std::to_string(size.height);
        bool right = small.rgba.size() == 4 * static_cast<size_t>(size.width) * static_cast<size_t>(size.height);
        for (size_t i = 0; right && i < small.rgba.size(); i += 4) {
            const float x = (static_cast<float>(i / 4 % static_cast<size_t>(size.width)) + 0.5f) * 300 / static_cast<float>(size.width);
            const float y = (static_cast<float>(i / 4 / static_cast<size_t>(size.width)) + 0.5f) * 200 / static_cast<float>(size.height);
            right = std::abs(static_cast<float>(small.rgba[i]) - x / 2) < 1.6f && std::abs(static_cast<float>(small.rgba[i + 1]) - y) < 1.6f &&
                    small.rgba[i + 2] >= 199 && small.rgba[i + 2] <= 200 && small.rgba[i + 3] >= 199;
        }
        check(right, "a picture that becomes smaller: " + what);
    }
}

double now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

int draw_light(char** arguments, int count) {
    show_nothing();
    std::vector<uint8_t> pack;
    Window window;
    Screen screen;
    WaitingLight light;
    WindowSettings settings;
    std::string error;
    settings.title = "test";
    settings.full_screen = false;
    settings.hidden = settings.fixed = true;
    const bool good = sscanf(arguments[2], "%dx%d", &settings.width, &settings.height) == 2 && read_file(arguments[0], pack) && window.open(settings, error) &&
                      screen.start(window, error) && light.start({pack.data(), pack.size()}, error, false, count > 7 ? arguments[7] : "");
    if (!good) return printf("it cannot be drawn: %s\n", error.c_str()), 1;
    const int64_t steps = std::llround(atof(arguments[4]) * 60);
    const double part = count > 6 ? atof(arguments[6]) : -1;
    const Size size = {window.whole_width(), window.whole_height()};
    for (int64_t step = 0; step <= steps; step++) {
        screen.begin();
        light.draw(size, {0, 0, size.width, size.height}, step, arguments[5], part < 0 ? part : part * static_cast<double>(step) / static_cast<double>(std::max<int64_t>(steps, 1)));
    }
    const std::vector<uint8_t> file = write_png(screen.read(), Packing::kQuick);
    const bool written = write_file(arguments[1], {file.data(), file.size()}, error);
    light.stop();
    screen.stop();
    window.close();
    return written ? 0 : 1;
}

int draw(char** arguments, int count) {
    show_nothing();
    std::vector<uint8_t> pack;
    Window window;
    Screen screen;
    FirstPage page;
    WindowSettings settings;
    int left = 0, top = 0, right = 0, bottom = 0;
    std::string error;
    settings.title = "test";
    settings.full_screen = false;
    settings.hidden = settings.fixed = true;
    const bool good = sscanf(arguments[2], "%dx%d", &settings.width, &settings.height) == 2 &&
                      sscanf(arguments[3], "%d:%d:%d:%d", &left, &top, &right, &bottom) == 4 && read_file(arguments[0], pack) &&
                      window.open(settings, error) && screen.start(window, error);
    const double begin = now();
    if (!good || !page.start({pack.data(), pack.size()}, error, false, count > 9 ? arguments[9] : "")) return printf("it cannot be drawn: %s\n", error.c_str()), 1;
    const double started = now();
    const std::string how = count > 8 ? arguments[8] : "";
    const FirstStart::Page text = {arguments[6], arguments[7], atof(arguments[4]), how == "stands"};
    const double end = atof(arguments[5]);
    const Size size = {window.whole_width(), window.whole_height()};
    const Area safe = {left, top, size.width - left - right, size.height - top - bottom};
    double first = 0;
    for (double time = 0; time <= end; time += 1.0 / 60) {
        screen.begin();
        if (!text.line.empty()) page.show(text);
        if (how == "done" && time > end - 0.75) page.finish();
        page.draw(size, safe, time, static_cast<float>(atof(how.c_str())));
        if (time == 0) screen.wait(), first = now();
    }
    std::vector<uint8_t> file = write_png(screen.read(), Packing::kQuick);
    const bool written = write_file(arguments[1], {file.data(), file.size()}, error);
    printf("%dx%d: reading the pictures took %.0f ms, the first picture %.0f ms\n", size.width, size.height, (started - begin) * 1000, (first - started) * 1000);
    page.stop();
    screen.stop();
    window.close();
    return written ? 0 : 1;
}

}  // namespace

int main(int count, char** arguments) {
    if (count > 6 && std::strcmp(arguments[4], "light") == 0) return draw_light(arguments + 1, count - 1);
    if (count > 8) return draw(arguments + 1, count - 1);
    for (const Size window : {Size{320, 240}, Size{480, 320}, Size{640, 480}, Size{720, 720}, Size{800, 480}, Size{854, 480}, Size{1024, 768}, Size{1280, 720},
                              Size{1280, 800}, Size{1280, 960}, Size{1920, 1080}, Size{1920, 1152}, Size{2400, 1080}, Size{2560, 1080}, Size{2880, 1920},
                              Size{3440, 1440}, Size{3840, 2160}, Size{240, 320}, Size{480, 640}, Size{720, 1280}, Size{1080, 1920}, Size{1080, 2400},
                              Size{1000, 1000}, Size{1450, 1000}, Size{1440, 1000}, Size{1200, 1000}}) {
        check_layout(window, {0, 0, window.width, window.height});
        const int notch = std::max(window.width, window.height) / 20;
        const bool upright = window.height > window.width;
        check_layout(window, upright ? Area{0, notch, window.width, window.height - 2 * notch} : Area{notch, 0, window.width - notch, window.height});
    }
    check_shrink();
    return result();
}
