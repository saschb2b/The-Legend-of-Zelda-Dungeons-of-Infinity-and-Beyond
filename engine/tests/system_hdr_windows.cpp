// Tries the way to a display with HDR on Windows, in a window that nobody sees. Whether the display has HDR does not matter for that. Drivers without what it
// needs are only named: the game goes on without HDR there. With --capture it opens a visible window instead, to test desktop screenshots.
//
// Machines for tests have no such driver. On a PC of somebody it is built with -mwindows, so that nothing appears there, and writes hdr-test.txt beside itself.
#define SDL_MAIN_HANDLED  // a plain main(), also on Windows
#include <SDL.h>

#include "tests/system_checks.h"

#if defined(_WIN32)

#include <io.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

#include "core/log.h"
#include "core/stopwatch.h"
#include "system/hdr_windows.h"
#include "system/window.h"
// Last, because windows.h has short words of its own
#include "system/windows_parts.h"

#include <psapi.h>

using namespace beyond;

namespace {

constexpr uint32_t kFramebuffer = 0x8D40, kAttachment = 0x8CE0, kTexture = 0x0DE1, kComplete = 0x8CD5, kColour = 0x4000, kScissor = 0x0C11;

float number_of(uint16_t half) {
    const int power = half >> 10 & 31;
    const float part = static_cast<float>(half & 1023) / 1024;
    const float size = power == 0 ? std::ldexp(part, -14) : std::ldexp(1 + part, power - 15);
    return half >> 15 ? -size : size;
}

struct Drawing {
    void (*make)(int, uint32_t*) = nullptr;
    void (*bind)(uint32_t, uint32_t) = nullptr;
    void (*attach)(uint32_t, uint32_t, uint32_t, uint32_t, int) = nullptr;
    uint32_t (*state)(uint32_t) = nullptr;
    void (*colour)(float, float, float, float) = nullptr;
    void (*clear)(uint32_t) = nullptr;
    void (*enable)(uint32_t) = nullptr;
    void (*disable)(uint32_t) = nullptr;
    void (*part)(int, int, int, int) = nullptr;
    void (*finish)() = nullptr;
    uint32_t framebuffer = 0;

    bool load() {
        const auto find = [](auto& function, const char* name) {
            function = reinterpret_cast<std::remove_reference_t<decltype(function)>>(Window::find_function(name));
            return function != nullptr;
        };
        const bool good = find(make, "glGenFramebuffers") && find(bind, "glBindFramebuffer") && find(attach, "glFramebufferTexture2D") && find(state, "glCheckFramebufferStatus") &&
                          find(colour, "glClearColor") && find(clear, "glClear") && find(enable, "glEnable") && find(disable, "glDisable") && find(part, "glScissor") &&
                          find(finish, "glFinish");
        if (good) make(1, &framebuffer);
        return good;
    }

    // All of it dark blue, and what is above on the left so many times as bright as 80 candelas. `middle`: the same for a spot at half its height
    void paint(float bright, float middle, int height) const {
        disable(kScissor);
        colour(0, 0, 0.0125f, 1);
        clear(kColour);
        enable(kScissor);
        part(0, 0, 20, 10);  // its upper row comes first
        colour(bright, 1, 0.5f, 1);
        clear(kColour);
        part(100, height / 2 - 5, 10, 10);
        colour(0, middle, 0, 1);
        if (middle > 0) clear(kColour);
        disable(kScissor);
    }

    bool draw(uint32_t texture, float bright, float middle = 0, int height = 0) const {
        bind(kFramebuffer, framebuffer);
        attach(kFramebuffer, kAttachment, kTexture, texture, 0);
        if (state(kFramebuffer) != kComplete) return false;
        paint(bright, middle, height);
        bind(kFramebuffer, 0);
        return true;
    }
};

// Whether that is what Direct3D has.
void check_picture(HdrWindows& way, float bright, const std::string& what) {
    const std::vector<uint16_t> halves = way.read();
    const size_t width = static_cast<size_t>(way.width()), height = static_cast<size_t>(way.height());
    if (halves.size() != 4 * width * height) return check(false, what + ": nothing can be read");
    size_t wrong = 0;
    for (size_t y = 0; y < height; y++) {
        for (size_t x = 0; x < width; x++) {
            const uint16_t* const pixel = &halves[4 * (y * width + x)];
            const bool is_bright = x < 20 && y < 10;
            const float wanted[] = {is_bright ? bright : 0, is_bright ? 1.0f : 0, is_bright ? 0.5f : 0.0125f};
            bool good = true;
            for (int i = 0; i < 3; i++) good = good && std::fabs(number_of(pixel[i]) - wanted[i]) <= 0.001f * wanted[i];
            wrong += !good;
        }
    }
    const uint16_t* const last = &halves[4 * (width * height - 1)];
    check(wrong == 0, what + ": " + std::to_string(wrong) + " pixels of " + std::to_string(width * height) + " are wrong, the last one is " +
                          std::to_string(number_of(last[0])) + " " + std::to_string(number_of(last[1])) + " " + std::to_string(number_of(last[2])));
}

// What the program has taken, in MB, also on the graphics chip as far as Windows counts that for it.
int memory() {
    PROCESS_MEMORY_COUNTERS_EX taken = {};
    taken.cb = sizeof taken;
    const auto ask = function_of<BOOL(WINAPI*)(HANDLE, PROCESS_MEMORY_COUNTERS*, DWORD)>(windows_library(L"kernel32.dll"), "K32GetProcessMemoryInfo");
    return ask && ask(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&taken), sizeof taken) ? static_cast<int>(taken.PrivateUsage >> 20) : 0;
}

double milliseconds(double since) { return (Stopwatch::now() - since) * 1000; }

WindowSettings settings_for(bool wants_hdr) {
    WindowSettings settings;
    settings.title = "test";
    settings.width = 1280;
    settings.height = 720;
    settings.full_screen = false;
    settings.hidden = true;
    settings.hdr.wanted = wants_hdr;
    return settings;
}

// Only on request, with the window in front. Read one pixel of the desktop, because the game's own pictures are right even when Windows has an old one.
void capture(Window& window, bool hdr) {
    const HWND handle = handle_of(window.handle());
    Drawing drawing;
    if (!handle || !drawing.load()) return check(false, "no window to draw in");
    HdrWindows way;
    std::string error;
    if (hdr && !way.open(window.handle(), error)) return check(false, error);
    for (bool full : {true, false, true}) {
        window.set_full_screen(full);
        const std::string what = std::string(hdr ? "HDR" : "SDR") + (full ? " full screen" : " in a window");
        for (bool lit : {true, false, true}) {
            // Hold each state for several refreshes so that an ordinary wait for the display does not count as a stale picture.
            const double begun = Stopwatch::now();
            do {
                SDL_Event event;
                while (SDL_PollEvent(&event)) window.handle(event);
                if (window.closing()) return check(false, "the window was closed");
                const float green = lit ? 1.0f : 0.0f;
                if (hdr) {
                    if (!drawing.draw(way.begin(), 1, green, window.height()) || !way.show()) return check(false, "HDR: " + way.reason());
                } else {
                    drawing.paint(1, green, window.height());
                    window.swap();
                }
            } while (milliseconds(begun) < 250);
            POINT spot = {105, window.height() / 2};
            if (GetForegroundWindow() != handle || !ClientToScreen(handle, &spot)) return check(false, "the test needs the foreground");
            const HDC desktop = GetDC(nullptr);
            if (!desktop) return check(false, "Windows cannot read the desktop");
            const COLORREF pixel = GetPixel(desktop, spot.x, spot.y);
            ReleaseDC(nullptr, desktop);
            check(pixel != CLR_INVALID && (GetGValue(pixel) > 32) == lit, what + (lit ? " should show the green spot" : " should be dark again"));
        }
        printf("      %s, %d x %d\n", what.c_str(), window.width(), window.height());
    }
}

void check_capture(bool hdr) {
    Window window;
    WindowSettings settings = settings_for(hdr);
    settings.hidden = false;
    settings.full_screen = true;
    std::string error;
    if (!window.open(settings, error)) return check(false, error);
    if (hdr && !look_at_hdr_display(window.handle()).on) printf("      no HDR on this display, tried SDR only\n");
    else capture(window, hdr);
    window.close();
}

// Pictures in several sizes and then as many as there is time for, each one read back.
void check_pictures(HdrWindows& way, Window& window, const Drawing& drawing) {
    const int sizes[][2] = {{1280, 720}, {1600, 900}, {640, 360}, {1280, 720}};
    for (const auto& size : sizes) {
        SDL_SetWindowSize(window.handle(), size[0], size[1]);
        SDL_PumpEvents();
        const std::string what = std::to_string(size[0]) + " x " + std::to_string(size[1]);
        const uint32_t texture = way.begin();
        check(texture != 0 && way.width() == size[0] && way.height() == size[1], what + ": it follows the window, " + way.reason());
        check(texture != 0 && drawing.draw(texture, 10), what + ": OpenGL draws into it");
        check(way.show(), what + ": it is shown, " + way.reason());
        check_picture(way, 10, what);
        check(way.show_again(), what + ": it is shown again, " + way.reason());
    }
    constexpr int kMost = 700;
    constexpr double kLongest = 6000;
    const double begun = Stopwatch::now();
    int shown = 0, count = 0;
    for (; count < kMost && milliseconds(begun) < kLongest; count++) {
        const uint32_t texture = way.begin();
        shown += texture != 0 && drawing.draw(texture, static_cast<float>(count % 100)) && way.show();
        SDL_PumpEvents();
    }
    printf("      %d pictures in %.0f ms\n", shown, milliseconds(begun));
    check_same(shown, count, "pictures one after the other, " + way.reason());
    check_picture(way, static_cast<float>((count - 1) % 100), "the last of them");
    // How the program finds out by itself whether its pictures get there
    uint32_t seen[4] = {};
    const float middles[] = {0, 1, 1, 2};
    double longest = 0;
    for (int i = 0; i < 4; i++) {
        check(drawing.draw(way.begin(), 5, middles[i], way.height()) && way.show(), "a picture to look back at, " + way.reason());
        const double before = Stopwatch::now();
        seen[i] = way.look_back();
        longest = std::max(longest, milliseconds(before));
    }
    check(seen[0] == 0, "nothing in it is light");
    check(seen[1] != 0 && seen[1] == seen[2], "light, and twice the same");
    check(seen[3] != 0 && seen[3] != seen[1], "another light is another picture");
    printf("      looking back took %.1f ms at most\n", longest);
}

// In the present context, which has to be an ordinary OpenGL. The way is opened and closed as often as somebody would who tries the settings.
void check_way(Window& window) {
    Drawing drawing;
    check(drawing.load(), "what a test needs to draw");
    HdrWindows way;
    std::string error;
    const int before = memory();
    int first = 0;
    constexpr int kTimes = 12;
    for (int turn = 0; turn < kTimes; turn++) {
        const double begun = Stopwatch::now();
        if (!way.open(window.handle(), error)) return check(false, "the way: " + error);
        if (turn < 2) printf("      %s, ready after %.0f ms\n", way.description().c_str(), milliseconds(begun));
        check(!way.is_outdated(), "the window is where it was");
        check(!way.show_again(), "there is nothing yet to show again");
        if (turn == 0) check_pictures(way, window, drawing);
        for (int i = 0; i < 3; i++) check(drawing.draw(way.begin(), 5) && way.show(), "opened once more, " + way.reason());
        check_picture(way, 5, "opened once more");
        // It ends in the middle of a picture, and OpenGL goes on in its window.
        way.begin();
        way.close();
        check(!way.is_open() && way.begin() == 0 && !way.show() && !way.show_again(), "it is closed");
        window.swap();
        drawing.finish();
        if (turn == 0) first = memory();
    }
    const int last = memory();
    way.let_go();
    printf("      memory: %d MB before, %d after the first time, %d after %d times, %d when nothing is kept any more\n", before, first, last, kTimes, memory());
}

// Another display has another light, or none at all.
void check_displays(Window& window) {
    for (const Display& display : window.displays()) {
        SDL_SetWindowPosition(window.handle(), display.x + 100, display.y + 100);
        SDL_PumpEvents();
        double begun = Stopwatch::now();
        const HdrDisplay found = look_at_hdr_display(window.handle());
        const double first = milliseconds(begun);
        begun = Stopwatch::now();
        look_at_hdr_display(window.handle());
        const auto number = [](float value) { return static_cast<double>(value); };
        printf("      display %d x %d at %d, %d: %s, white %.0f, brightest %.0f, all over %.0f candelas%s. The first look took %.2f ms, the next one %.2f ms\n", display.width,
               display.height, display.x, display.y, found.on ? "HDR" : "no HDR", number(found.white), number(found.brightest), number(found.whole),
               found.measured ? "" : " (nobody knows)", first, milliseconds(begun));
    }
    SDL_SetWindowPosition(window.handle(), SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
    SDL_PumpEvents();
}

// As in the game: whoever does not want HDR has an OpenGL ES, whoever switches it on gets an ordinary one, and only on a display that has it.
void check_switching() {
    Window window;
    std::string error;
    if (!window.open(settings_for(false), error)) return check(false, error);
    if (!HdrWindows::is_possible()) {
        printf("      this driver shares no pictures with Direct3D\n");
        check(window.hdr.never && !window.can_lose_context(), "so there is no HDR");
        return window.close();
    }
    check_displays(window);
    const bool is_there = look_at_hdr_display(window.handle()).on;
    printf("      at first the OpenGL %s\n", HdrWindows::fits_context() ? "is an ordinary one" : "is an OpenGL ES");
    check_same(window.can_lose_context(), has_hdr_display(), "another context can only come where it may be needed");
    if (is_there && window.can_lose_context()) {
        for (int turn = 0; turn < 2; turn++) {
            window.hdr.wanted = true;
            window.lose_context();
            check(HdrWindows::fits_context() && !window.hdr.never, "who wants HDR gets an ordinary OpenGL");
            check_way(window);
            window.hdr.wanted = false;
            window.lose_context();
            printf("      memory: %d MB in the next context\n", memory());
        }
    }
    window.close();
    if (!window.open(settings_for(true), error)) return check(false, error);
    check_same(HdrWindows::fits_context(), is_there, "who has chosen HDR at an earlier start gets that OpenGL at once, where the display has it");
    window.close();
}

// Whatever the display is.
void check_ordinary() {
    SDL_setenv("BEYOND_OPENGL", "normal", 1);
    Window window;
    std::string error;
    if (!window.open(settings_for(false), error)) return check(false, error);
    if (HdrWindows::is_possible()) check_way(window);
    window.close();
    SDL_setenv("BEYOND_OPENGL", "", 1);
}

}  // namespace

int main(int count, char** words) {
    if (_fileno(stdout) < 0 && !freopen("hdr-test.txt", "w", stdout)) return 1;
    setvbuf(stdout, nullptr, _IONBF, 0);  // A driver that breaks takes nothing with it that was said before.
    log_file() = stdout;
    if (count == 2 && std::strcmp(words[1], "--capture") == 0) {
        check_capture(false);
        check_capture(true);
    } else {
        check_switching();
        check_ordinary();
    }
    SDL_Quit();
    return result();
}

#else

int main() { return beyond::result(); }

#endif
