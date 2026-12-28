// The window keeps the numbers that are drawn into it, whatever its driver has chosen: system/window_curve.h. What is drawn is compared with what the window has
// stored, and that is asked of a copy: whoever only reads the window could get back what was drawn while the player sees something else.
#define SDL_MAIN_HANDLED  // a plain main(), also on Windows
#include "system/window_curve.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <utility>

#include "system/window.h"
#include "tests/no_window.h"
#include "tests/system_checks.h"

using namespace beyond;

namespace {

#if defined(_WIN32)
#define GL_CALL __stdcall
#else
#define GL_CALL
#endif

constexpr unsigned kBends = 0x8DB9, kFramebuffer = 0x8D40, kColours = 0x8CE0, kTexture = 0x0DE1, kRgba = 0x1908, kBytes = 0x1401, kColourBuffer = 0x4000;

// --- Drivers of all kinds, made up ---------------------------------------------------------------------------------------

struct Driver {
    bool is_curved = false, is_normal = false;  // its window, and its OpenGL
    bool knows_question = true, has_switch = true, obeys = true, has_alpha = true;
    // What there is in it
    bool bends = false;
    float light = 0;
    int stored = 200;                           // in the window. What was there before the first picture nobody knows
    std::map<unsigned, int> textures;
    unsigned texture = 0, framebuffer = 0, attached = 0, made = 0, error = 0;
};
Driver driver;

int curved(float light) { return static_cast<int>(std::lround(255 * (light <= 0.0031308f ? 12.92f * light : 1.055f * std::pow(light, 1 / 2.4f) - 0.055f))); }
// How such a driver gives a window back that is read.
int straight(int stored) {
    const float number = static_cast<float>(stored) / 255;
    return static_cast<int>(std::lround(255 * (number <= 0.04045f ? number / 12.92f : std::pow((number + 0.055f) / 1.055f, 2.4f))));
}

unsigned GL_CALL get_error() { return std::exchange(driver.error, 0u); }
const uint8_t* GL_CALL get_string(unsigned) { return reinterpret_cast<const uint8_t*>(driver.is_normal ? "2.1 (made up)" : "OpenGL ES 3.2 (made up)"); }
void GL_CALL get_number(unsigned, int* value) { *value = static_cast<int>(driver.framebuffer); }
void GL_CALL get_part(unsigned, unsigned part, unsigned, int* value) {
    if (!driver.knows_question || part != (driver.is_normal ? 0x0402u : 0x0405u)) driver.error = 0x500;
    else *value = driver.is_curved ? 0x8C40 : 0x2601;
}
void GL_CALL disable(unsigned what) {
    if (what != kBends || !driver.has_switch) driver.error = 0x500;
    else if (driver.obeys) driver.bends = false;
}
void GL_CALL clear_colour(float red, float, float, float) { driver.light = red; }
void GL_CALL clear(unsigned) { driver.stored = driver.is_curved && driver.bends ? curved(driver.light) : static_cast<int>(std::lround(255 * driver.light)); }
void GL_CALL make(int, unsigned* thing) { *thing = ++driver.made; }
void GL_CALL bind_texture(unsigned, unsigned texture) { driver.texture = texture; }
unsigned form_of_texture = 0;
void GL_CALL fill_texture(unsigned, int, int form, int, int, int, unsigned, unsigned, const void*) {
    form_of_texture = static_cast<unsigned>(form);
    driver.textures[driver.texture] = 0;
}
void GL_CALL copy_window(unsigned, int, int, int, int, int, int, int) {
    if (form_of_texture == kRgba && !driver.has_alpha) driver.error = 0x502;
    else driver.textures[driver.texture] = driver.stored;
}
void GL_CALL delete_textures(int, const unsigned* texture) { driver.textures.erase(*texture); }
void GL_CALL bind_framebuffer(unsigned, unsigned framebuffer) { driver.framebuffer = framebuffer; }
void GL_CALL attach(unsigned, unsigned, unsigned, unsigned texture, int) { driver.attached = texture; }
unsigned GL_CALL is_complete(unsigned) { return 0x8CD5; }
void GL_CALL delete_framebuffers(int, const unsigned*) { driver.attached = 0; }
void GL_CALL read(int, int, int, int, unsigned, unsigned, void* pixels) {
    const int grey = driver.framebuffer ? driver.textures[driver.attached] : driver.is_curved ? straight(driver.stored) : driver.stored;
    std::memset(pixels, grey, 4);
}

void* find_made_up(const char* name) {
    static const std::map<std::string, void*> functions = {
        {"glGetError", reinterpret_cast<void*>(get_error)}, {"glGetString", reinterpret_cast<void*>(get_string)}, {"glGetIntegerv", reinterpret_cast<void*>(get_number)},
        {"glGetFramebufferAttachmentParameteriv", reinterpret_cast<void*>(get_part)}, {"glDisable", reinterpret_cast<void*>(disable)},
        {"glClearColor", reinterpret_cast<void*>(clear_colour)}, {"glClear", reinterpret_cast<void*>(clear)}, {"glGenTextures", reinterpret_cast<void*>(make)},
        {"glBindTexture", reinterpret_cast<void*>(bind_texture)}, {"glTexImage2D", reinterpret_cast<void*>(fill_texture)},
        {"glCopyTexSubImage2D", reinterpret_cast<void*>(copy_window)}, {"glDeleteTextures", reinterpret_cast<void*>(delete_textures)},
        {"glGenFramebuffers", reinterpret_cast<void*>(make)}, {"glBindFramebuffer", reinterpret_cast<void*>(bind_framebuffer)},
        {"glFramebufferTexture2D", reinterpret_cast<void*>(attach)}, {"glCheckFramebufferStatus", reinterpret_cast<void*>(is_complete)},
        {"glDeleteFramebuffers", reinterpret_cast<void*>(delete_framebuffers)}, {"glReadPixels", reinterpret_cast<void*>(read)}};
    const auto found = functions.find(name);
    return found == functions.end() ? nullptr : found->second;
}

// `is_known`: whether the system says that its window is curved. `looks`: as on Windows. `grey`: what the player sees in the end instead of the game's 105.
void check_driver(const std::string& name, const Driver& given, bool is_known, bool looks, WindowCurve::State state, int grey, const std::string& words) {
    driver = given;
    driver.bends = !given.is_normal;  // that is how they begin
    const WindowCurve curve = WindowCurve::switch_off(find_made_up, is_known, looks);
    check_same(static_cast<int>(curve.state), static_cast<int>(state), name);
    check_same(curve.describe(), words, name);
    check(driver.textures.empty() && !driver.texture && !driver.framebuffer && !driver.attached && !driver.error && driver.light == 0, name + ", nothing is left behind");
    driver.light = 105.0f / 255;
    clear(kColourBuffer);
    check_same(driver.stored, grey, name + ", what the player sees");
}

void check_made_up() {
    const std::string off = "The window is sRGB, and that is switched off.", on = "The window is sRGB, and this driver does not let that be switched off.";
    Driver plain;
    check_driver("an ordinary window", plain, false, false, WindowCurve::kNone, 105, "The window is linear.");
    check_driver("an ordinary window on Windows", plain, false, true, WindowCurve::kNone, 105, "The window is linear. A grey of 105 is 105 in it.");
    plain.knows_question = plain.has_switch = false;
    check_driver("an old OpenGL ES", plain, false, true, WindowCurve::kNone, 105, "The window is linear. A grey of 105 is 105 in it.");

    Driver curved;
    curved.is_curved = true;
    const std::string mended = off + " A grey of 105 was 172 in it and is 105 now.";
    check_driver("a window that bends", curved, false, false, WindowCurve::kOff, 105, mended);
    curved.has_alpha = false;
    check_driver("one without an alpha", curved, false, false, WindowCurve::kOff, 105, mended);
    curved.knows_question = false;
    check_driver("one of which only the system knows", curved, true, false, WindowCurve::kOff, 105, mended);
    check_driver("one of which nobody says it", curved, false, true, WindowCurve::kOff, 105, mended);
    curved.obeys = false;
    check_driver("a driver that says yes and goes on", curved, true, true, WindowCurve::kOn, 172, on + " A grey of 105 is 172 in it.");
    curved.has_switch = false;
    check_driver("a driver without a switch", curved, true, true, WindowCurve::kOn, 172, on + " A grey of 105 is 172 in it.");

    Driver normal;
    normal.is_curved = normal.is_normal = true;
    check_driver("a normal OpenGL", normal, true, true, WindowCurve::kOff, 105, off + " A grey of 105 was 105 in it and is 105 now.");
}

// --- The one of this computer --------------------------------------------------------------------------------------------

template <typename Function>
Function find(const char* name) {
    void* const address = Window::find_function(name);
    check(address != nullptr, std::string("OpenGL has ") + name);
    return reinterpret_cast<Function>(address);
}

struct Gl {
    void(GL_CALL* enable)(unsigned) = find<void(GL_CALL*)(unsigned)>("glEnable");
    void(GL_CALL* clear_colour)(float, float, float, float) = find<void(GL_CALL*)(float, float, float, float)>("glClearColor");
    void(GL_CALL* clear)(unsigned) = find<void(GL_CALL*)(unsigned)>("glClear");
    void(GL_CALL* make_textures)(int, unsigned*) = find<void(GL_CALL*)(int, unsigned*)>("glGenTextures");
    void(GL_CALL* bind_texture)(unsigned, unsigned) = find<void(GL_CALL*)(unsigned, unsigned)>("glBindTexture");
    void(GL_CALL* fill)(unsigned, int, int, int, int, int, unsigned, unsigned, const void*) =
        find<void(GL_CALL*)(unsigned, int, int, int, int, int, unsigned, unsigned, const void*)>("glTexImage2D");
    void(GL_CALL* copy)(unsigned, int, int, int, int, int, int, int) = find<void(GL_CALL*)(unsigned, int, int, int, int, int, int, int)>("glCopyTexSubImage2D");
    void(GL_CALL* make_framebuffers)(int, unsigned*) = find<void(GL_CALL*)(int, unsigned*)>("glGenFramebuffers");
    void(GL_CALL* bind_framebuffer)(unsigned, unsigned) = find<void(GL_CALL*)(unsigned, unsigned)>("glBindFramebuffer");
    void(GL_CALL* attach)(unsigned, unsigned, unsigned, unsigned, int) = find<void(GL_CALL*)(unsigned, unsigned, unsigned, unsigned, int)>("glFramebufferTexture2D");
    unsigned(GL_CALL* is_complete)(unsigned) = find<unsigned(GL_CALL*)(unsigned)>("glCheckFramebufferStatus");
    void(GL_CALL* read)(int, int, int, int, unsigned, unsigned, void*) = find<void(GL_CALL*)(int, int, int, int, unsigned, unsigned, void*)>("glReadPixels");
    unsigned(GL_CALL* error)() = find<unsigned(GL_CALL*)()>("glGetError");
};

// What `window` has stored of a grey that is drawn. -1 if this computer cannot copy it. A picture of our own in place of the window is read as it is: Radeons under
// Windows take the curve out of a copy of such a picture, which they do not do with a window.
int stored(const Gl& gl, unsigned window, int grey) {
    const float light = static_cast<float>(grey) / 255;
    gl.bind_framebuffer(kFramebuffer, window);
    gl.clear_colour(light, light, light, 1);
    gl.clear(kColourBuffer);
    uint8_t pixel[4] = {};
    if (window != 0) {
        gl.read(3, 3, 1, 1, kRgba, kBytes, pixel);
        return pixel[1];
    }
    unsigned texture = 0, framebuffer = 0;
    gl.make_textures(1, &texture);
    gl.bind_texture(kTexture, texture);
    int seen = -1;
    for (const unsigned form : {0x1907u, kRgba}) {
        gl.fill(kTexture, 0, static_cast<int>(form), 1, 1, 0, form, kBytes, nullptr);
        while (gl.error()) continue;
        gl.bind_framebuffer(kFramebuffer, window);
        gl.copy(kTexture, 0, 0, 0, 3, 3, 1, 1);
        if (gl.error()) continue;
        gl.make_framebuffers(1, &framebuffer);
        gl.bind_framebuffer(kFramebuffer, framebuffer);
        gl.attach(kFramebuffer, kColours, kTexture, texture, 0);
        if (gl.is_complete(kFramebuffer) != 0x8CD5) continue;
        gl.read(0, 0, 1, 1, kRgba, kBytes, pixel);
        seen = pixel[1];
        break;
    }
    gl.bind_framebuffer(kFramebuffer, window);
    return seen;
}

void check_greys(const Gl& gl, unsigned window, const std::string& what) {
    for (const int grey : {0, 20, 64, 105, 160, 220, 255}) {
        const int is = stored(gl, window, grey);
        check(is < 0 || std::abs(is - grey) <= 1, what + ": a grey of " + std::to_string(grey) + " is " + std::to_string(is));
    }
}

// A window in memory. On Windows and macOS it is one of the real driver that nobody sees.
void check_window(const char* kind) {
    SDL_setenv("BEYOND_OPENGL", kind, 1);
    const std::string name = std::string("BEYOND_OPENGL=") + kind;
    Window window;
    WindowSettings settings;
    settings.width = 64, settings.height = 48;
    settings.full_screen = false;
    settings.hidden = settings.loses = true;
    std::string error;
    const bool is_open = window.open(settings, error);
    check(is_open, name + ": " + error);
    if (!is_open) return;
    const std::string words = window.curve().describe();
    printf("      %s: %s\n", name.c_str(), words.c_str());
    const Gl gl;
    check_greys(gl, 0, name);
    window.lose_context();
    check_same(window.curve().describe(), words, name + ", with a new context");
    check_greys(gl, 0, name + ", with a new context");

    // A picture in memory that bends, in place of the window: whoever cannot get such a window has at least this one, from the same driver.
    unsigned texture = 0, framebuffer = 0;
    gl.make_textures(1, &texture);
    gl.bind_texture(kTexture, texture);
    gl.fill(kTexture, 0, 0x8C43, 8, 8, 0, kRgba, kBytes, nullptr);
    gl.make_framebuffers(1, &framebuffer);
    gl.bind_framebuffer(kFramebuffer, framebuffer);
    gl.attach(kFramebuffer, kColours, kTexture, texture, 0);
    if (gl.error() || gl.is_complete(kFramebuffer) != 0x8CD5) {
        printf("      %s: this driver draws into no picture that is sRGB\n", name.c_str());
    } else {
        gl.enable(kBends);  // a normal OpenGL does not do it by itself
        while (gl.error()) continue;
        check(std::abs(stored(gl, framebuffer, 105) - 172) <= 1, name + ", it bends: a grey of 105 is " + std::to_string(stored(gl, framebuffer, 105)));
        const WindowCurve curve = WindowCurve::switch_off(Window::find_function, false, false);  // It asks a copy, so its numbers are only right for a window.
        check_same(static_cast<int>(curve.state), static_cast<int>(WindowCurve::kOff), name + ", a picture that bends. " + curve.describe());
        check_greys(gl, framebuffer, name + ", a picture that bends no more");
    }
    window.close();
    SDL_setenv("BEYOND_OPENGL", "", 1);
}

}  // namespace

int main() {
    show_nothing();
    check_made_up();
    for (const char* const kind : {"", "normal", "srgb"}) check_window(kind);
    return result();
}
