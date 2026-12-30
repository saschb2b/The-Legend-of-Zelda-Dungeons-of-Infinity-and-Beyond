// Tries the window without showing one: SDL's driver "offscreen" draws into memory with the same OpenGL.
#define SDL_MAIN_HANDLED  // a plain main(), also on Windows
#include <SDL.h>

#include <cmath>
#include <cstdint>
#include <cstring>

#include "system/platform.h"
#include "system/window.h"
#include "tests/no_window.h"
#include "tests/system_checks.h"
#include "tests/system_events.h"
#include "system/windows_parts.h"  // last, because windows.h has short names of its own

using namespace beyond;

namespace {

#if defined(_WIN32)
#define GL_CALL __stdcall
#else
#define GL_CALL
#endif

template <typename Function>
Function find(const char* name) {
    void* address = Window::find_function(name);
    check(address != nullptr, std::string("OpenGL has ") + name);
    return reinterpret_cast<Function>(address);
}

WindowSettings settings_for(int width, int height) {
    WindowSettings settings;
    settings.title = "test";
    settings.width = width;
    settings.height = height;
    settings.full_screen = false;
    settings.hidden = true;
    return settings;
}

// Without a window there is nothing to try.
bool open(Window& window, const WindowSettings& settings, const std::string& what) {
    std::string error;
    const bool good = window.open(settings, error);
    check(good, what + ": " + error);
    return good;
}

void send(Uint32 type, int window_event = 0) {
    SDL_Event event = make_event(type);
    event.window.event = static_cast<Uint8>(window_event);
    SDL_PushEvent(&event);
}

void take(Window& window) {
    SDL_Event event;
    while (SDL_PollEvent(&event)) window.handle(event);
}

// The window has an OpenGL that draws, of the kind that was asked for.
void check_drawing(const char* kind, bool embedded) {
    SDL_setenv("BEYOND_OPENGL", embedded ? "" : "normal", 1);
    Window window;
    if (!open(window, settings_for(640, 480), std::string("open with ") + kind)) return;
    check_same(window.width(), 640, "width");
    check_same(window.height(), 480, "height");
    const auto text = find<const char*(GL_CALL*)(unsigned)>("glGetString");
    const auto colour = find<void(GL_CALL*)(float, float, float, float)>("glClearColor");
    const auto clear = find<void(GL_CALL*)(unsigned)>("glClear");
    const auto read = find<void(GL_CALL*)(int, int, int, int, unsigned, unsigned, void*)>("glReadPixels");
    if (!text || !colour || !clear || !read) return;
    const char* version = text(0x1F02);
    printf("      %s: %s\n", kind, version);
    const bool is_embedded = std::strncmp(version, "OpenGL ES", 9) == 0;
#if defined(_WIN32) || defined(__APPLE__)  // many computers have no OpenGL ES there, then it is a normal one, too
    check(embedded || !is_embedded, std::string(kind) + " is what it says");
#else
    check(is_embedded == embedded, std::string(kind) + " is what it says");
#endif
    uint8_t pixel[4] = {};
    colour(1, 0.2f, 0, 1);
    clear(0x4000);
    read(639, 479, 1, 1, 0x1908, 0x1401, pixel);
    check(pixel[0] == 255 && pixel[1] == 51 && pixel[2] == 0, "it draws with 8 bits for each colour");
    window.set_waiting(false);
    window.swap();
    window.close();
    SDL_setenv("BEYOND_OPENGL", "", 1);
}

#if !defined(_WIN32) && !defined(__APPLE__)  // many computers have only one of them there
void check_change() {
    SDL_setenv("BEYOND_OPENGL", "changes", 1);
    Window window;
    WindowSettings settings = settings_for(640, 480);
    settings.loses = true;
    if (!open(window, settings, "open to change")) return;
    for (const bool embedded : {true, false, true}) {
        const auto text = find<const char*(GL_CALL*)(unsigned)>("glGetString");
        const char* const version = text ? text(0x1F02) : nullptr;
        const bool is_embedded = version && std::strncmp(version, "OpenGL ES", 9) == 0;
        check(version && is_embedded == embedded, std::string("with =changes every new context is of the other kind: ") + (version ? version : "none"));
        window.lose_context();
    }
    window.close();
    SDL_setenv("BEYOND_OPENGL", "", 1);
}
#endif

// Corners of the window as SDL gives them, and where they are in the picture that was turned clockwise.
void check_turn(int degrees, bool swapped, const float (&corners)[4][2]) {
    const std::string name = "turned by " + std::to_string(degrees);
    SDL_setenv("BEYOND_TURN", std::to_string(degrees).c_str(), 1);
    Window window;
    if (!open(window, settings_for(640, 480), name + ", open")) return;
    check_same(window.turn(), degrees, name);
    check(window.width() == 640 && window.height() == 480, name + ", the size is that of the picture");
    const int across = swapped ? 480 : 640, down = swapped ? 640 : 480;
    check(window.pixel_width() == across && window.pixel_height() == down, name + ", OpenGL has the other one");
    for (int corner = 0; corner < 4; corner++) {
        const float right = static_cast<float>(corner % 2), bottom = static_cast<float>(corner / 2);
        const float x = 640 * corners[corner][0], y = 480 * corners[corner][1];
        float finger_x = right, finger_y = bottom, mouse_x = right * static_cast<float>(across), mouse_y = bottom * static_cast<float>(down);
        window.finger_to_picture(finger_x, finger_y);
        window.mouse_to_picture(mouse_x, mouse_y);
        const std::string which = name + ", corner " + std::to_string(corner);
        check(std::fabs(finger_x - x) < 0.01f && std::fabs(finger_y - y) < 0.01f, which + " with a finger");
        check(std::fabs(mouse_x - x) < 0.01f && std::fabs(mouse_y - y) < 0.01f, which + " with the mouse");
    }
    window.close();
    SDL_setenv("BEYOND_TURN", "", 1);
}

// The game may have only a part of the window. Then the pointers' places count from there, also outside of it.
void check_part(int degrees) {
    const std::string name = "a part of a window that is turned by " + std::to_string(degrees);
    SDL_setenv("BEYOND_TURN", std::to_string(degrees).c_str(), 1);
    Window window;
    WindowSettings settings = settings_for(640, 480);
    settings.pretends = true;
    settings.touch = {0, 0, 2.5f, 1, 2, 3, 4};
    if (!open(window, settings, name)) return;
    const TouchScreen& screen = window.touch_screen();
    check(screen.width == 640 && screen.height == 480 && screen.density == 2.5f, name + ", what the buttons get to know");
    check(screen.left == 1 && screen.top == 2 && screen.right == 3 && screen.bottom == 4, name + ", the edges");
    window.show_game_in({40, 60, 560, 315});
    check(window.width() == 560 && window.height() == 315 && window.game().x == 40 && window.game().y == 60, name + ", the game's size");
    check(window.whole_width() == 640 && window.whole_height() == 480, name + ", all of it");
    // The middle stays the middle, however the display is turned.
    float x = 0.5f, y = 0.5f;
    window.finger_to_picture(x, y);
    check(std::fabs(x - 280) < 0.01f && std::fabs(y - 180) < 0.01f, name + ", a finger for the game");
    x = y = 0.5f;
    window.finger_to_window(x, y);
    check(std::fabs(x - 320) < 0.01f && std::fabs(y - 240) < 0.01f, name + ", the same finger for the buttons");
    x = static_cast<float>(window.pixel_width()) / 2;
    y = static_cast<float>(window.pixel_height()) / 2;
    window.mouse_to_picture(x, y);
    check(std::fabs(x - 280) < 0.01f && std::fabs(y - 180) < 0.01f, name + ", the mouse");
    window.close();
    SDL_setenv("BEYOND_TURN", "", 1);
}

// A test can turn the phone that it pretends to have.
void check_turned_phone() {
    Window window;
    WindowSettings settings = settings_for(640, 360);
    settings.pretends = settings.changes = true;
    settings.touch = {0, 0, 2, 10, 20, 30, 40};
    if (!open(window, settings, "a phone")) return;
    check(window.takes_copies(), "its picture is drawn somewhere else first");
    window.turn_phone();
    const TouchScreen& screen = window.touch_screen();
    check(window.width() == 360 && window.height() == 640 && screen.width == 360 && screen.height == 640, "now it is upright");
    check(screen.left == 20 && screen.top == 10 && screen.right == 40 && screen.bottom == 30, "its edges went with it");
    window.turn_phone();
    check(window.width() == 640 && window.touch_screen().left == 10, "and back again");
    window.pull(500, 600);
    check(window.width() == 500 && window.height() == 600 && window.touch_screen().left == 10, "and a window is pulled to another shape");
    window.close();
}

void check_events() {
    Window window;
    WindowSettings settings = settings_for(800, 600);
    settings.hidden = false;  // the driver is still the one that shows nothing
    if (!open(window, settings, "open")) return;
    take(window);
    check(window.focused() && window.visible() && !window.closing(), "at the beginning");
    check(window.take_change() && !window.take_change(), "a change is reported once");
    check(!window.displays().empty() && window.display().width > 0, "there is a display");

    send(SDL_WINDOWEVENT, SDL_WINDOWEVENT_FOCUS_LOST);
    send(SDL_WINDOWEVENT, SDL_WINDOWEVENT_MINIMIZED);
    take(window);
    check(!window.focused() && !window.visible(), "minimised");
    send(SDL_WINDOWEVENT, SDL_WINDOWEVENT_RESTORED);
    send(SDL_WINDOWEVENT, SDL_WINDOWEVENT_FOCUS_GAINED);
    take(window);
    check(window.focused() && window.visible(), "back again");
    send(SDL_APP_WILLENTERBACKGROUND);
    take(window);
    check(!window.visible(), "an app in the background");
    send(SDL_APP_DIDENTERFOREGROUND);
    take(window);
    check(window.visible() && window.take_change(), "and back");
    send(SDL_WINDOWEVENT, SDL_WINDOWEVENT_MOVED);
    take(window);
    check(window.take_change(), "it may be on another display now");

    check(!window.full_screen(), "it is a window");
    window.show_game_in({0, 0, 800, 450});
    window.set_full_screen(true);
    take(window);
    const Display display = window.display();
    check(window.full_screen() && window.width() == display.width && window.height() == display.height, "full screen");
    window.set_full_screen(false);
    take(window);
    check(!window.full_screen(), "a window again");
#if SDL_VERSION_ATLEAST(2, 32, 0)  // the driver of older versions does not find the way back
    check(window.width() == 800 && window.height() == 600, "of the same size");
#endif
    window.show_pointer(true);
    window.show_pointer(false);
    window.move_pointer(10, 10);

    send(SDL_QUIT);
    take(window);
    check(window.closing(), "the program has to end");
    window.close();
    check(!window.closing() && window.width() == 0, "closed");
}

// Whoever closes the window may be asked first. A system that ends the program does not wait for an answer.
void check_end() {
    Window window;
    WindowSettings settings = settings_for(800, 600);
    settings.hidden = false;
    if (!open(window, settings, "open")) return;
    take(window);
    const auto ends = [&](bool by_player) { return window.closing() && window.closed_by_player() == by_player; };
#if defined(__APPLE__)
    constexpr bool kCommandQ = true;
#else
    constexpr bool kCommandQ = false;
#endif
    const auto click_cross = [&] {
        send(SDL_WINDOWEVENT, SDL_WINDOWEVENT_CLOSE);
        send(SDL_QUIT);  // SDL says that by itself right after the last window
        take(window);
    };
    click_cross();
    check(ends(true), "the player closes the window");
    window.stay();
    take(window);
    check(!window.closing() && window.visible() && window.focused(), "and stays");
    click_cross();
    check(ends(true), "once more");
    window.stay();

    SDL_Delay(150);
    send(SDL_QUIT);
    take(window);
    check(ends(kCommandQ), "the system ends the program while the question stands");
    window.stay();
    send(SDL_APP_TERMINATING);
    click_cross();
    check(ends(false), "nobody is asked any more, whatever they click");
    window.close();
    if (!open(window, settings, "open again")) return;
    take(window);
    check(!window.closing(), "it knows nothing of the last time");
    window.close();
}

void check_fixed() {
    Window window;
    WindowSettings settings = settings_for(800, 600);
    settings.hidden = false;
    settings.fixed = true;
    if (!open(window, settings, "open")) return;
    window.set_full_screen(true);
    take(window);
    check(window.full_screen() && window.width() == 800, "scripts believe in the full screen, but the window stays");
    window.close();
}

SDL_Event press(SDL_Scancode key, int with = KMOD_NONE, int repeat = 0) {
    SDL_Event event = make_event(SDL_KEYDOWN);
    event.key.keysym.scancode = key;
    event.key.keysym.mod = static_cast<Uint16>(with);
    event.key.repeat = static_cast<Uint8>(repeat);
    return event;
}

#if defined(_WIN32)
// SDL sets the window style anew on each of these three paths. A popup here can leave desktop captures on an old frame.
void check_desktop() {
    Window window;
    WindowSettings settings = settings_for(800, 600);
    settings.hidden = false;
    settings.full_screen = true;
    if (!open(window, settings, "start in full screen")) return;
    const HWND handle = handle_of(window.handle());
    const auto full = [&](const std::string& when) {
        take(window);
        RECT client = {};
        POINT corner = {};
        const Display display = window.display();
        check(handle && !(GetWindowLongW(handle, GWL_STYLE) & (WS_POPUP | WS_CAPTION | WS_THICKFRAME)), "full screen without a popup or a frame " + when);
        check(GetClientRect(handle, &client) && ClientToScreen(handle, &corner) && corner.x == display.x && corner.y == display.y &&
                  client.right == display.width && client.bottom == display.height,
              "the window fills the display " + when);
    };
    full("at the start");
    window.take_switch(press(SDL_SCANCODE_F11));
    take(window);
    check(window.width() == settings.width && window.height() == settings.height && (GetWindowLongW(handle, GWL_STYLE) & WS_CAPTION),
          "the window has its size and frame again");
    window.take_switch(press(SDL_SCANCODE_RETURN, KMOD_LALT));
    full("after Alt+Enter");
    SDL_MinimizeWindow(window.handle());
    take(window);
    SDL_RestoreWindow(window.handle());
    full("after restoring the window");
    window.close();
}
#endif

// The keys that change between a window and the full screen, wherever there are windows.
void check_switch() {
    Window window;
    WindowSettings settings = settings_for(800, 600);
    settings.hidden = false;
    if (!open(window, settings, "open")) return;
    if (has_windows()) {
        check(window.take_switch(press(SDL_SCANCODE_F11)) && window.full_screen(), "F11 fills the screen");
        check(window.take_switch(press(SDL_SCANCODE_F11, KMOD_NONE, 1)) && window.full_screen(), "once for each press");
        check(window.take_switch(press(SDL_SCANCODE_RETURN, KMOD_LALT)) && !window.full_screen(), "ALT and ENTER lead back");
    }
    check(!window.take_switch(press(SDL_SCANCODE_RETURN)) && !window.full_screen(), "ENTER alone is the game's");
    window.close();
    settings.fixed = true;
    if (!open(window, settings, "open")) return;
    check(!window.take_switch(press(SDL_SCANCODE_F11)) && !window.full_screen(), "a fixed window stays as it is");
    window.close();
}

void check_messages() {
    Window window;
    if (!open(window, settings_for(320, 240), "open")) return;
    window.show_message("      a message that only goes to the log");
    check(!window.ask("      a question that nobody can answer"), "no is the answer without a player");
    send(SDL_WINDOWEVENT, SDL_WINDOWEVENT_MINIMIZED);
    take(window);
    check(window.visible(), "a hidden window goes on");
    window.close();
}

void check_failure() {
    SDL_setenv("SDL_VIDEODRIVER", "nothing", 1);
    Window window;
    std::string error;
    WindowSettings settings = settings_for(320, 240);
    settings.hidden = false;
    const bool opened = window.open(settings, error);
    check(!opened && !error.empty(), "without a video driver");
    printf("      %s\n", error.c_str());
    window.close();
    show_nothing();
    if (open(window, settings, "the same window works afterwards")) window.close();
}

}  // namespace

int main(int, char**) {
    show_nothing();
    check_drawing("OpenGL ES", true);
    check_drawing("a normal OpenGL", false);
#if !defined(_WIN32) && !defined(__APPLE__)
    check_change();
#endif
    // Which corner of the picture lies in the window's corners: left top, right top, left bottom, right bottom.
    check_turn(0, false, {{0, 0}, {1, 0}, {0, 1}, {1, 1}});
    check_turn(90, true, {{0, 1}, {0, 0}, {1, 1}, {1, 0}});
    check_turn(180, false, {{1, 1}, {0, 1}, {1, 0}, {0, 0}});
    check_turn(270, true, {{1, 0}, {1, 1}, {0, 0}, {0, 1}});
    for (const int degrees : {0, 90, 180, 270}) check_part(degrees);
    check_turned_phone();
    check_events();
    check_end();
    check_fixed();
    check_switch();
#if defined(_WIN32)
    check_desktop();
#endif
    check_messages();
    check_failure();
    SDL_Quit();
    return result();
}
