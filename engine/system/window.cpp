#include "system/window.h"

#include <SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#if defined(__EMSCRIPTEN__)
#include <emscripten.h>
#include <emscripten/html5.h>
#endif

#include "core/log.h"
#include "core/png.h"
#include "system/hdr_way.h"
#include "system/flat_surface.h"
#include "system/own_program.h"
#include "system/platform.h"
#include "system/real_files.h"
#include "system/switch.h"
#include "system/windows_parts.h"

namespace beyond {

namespace {

#if defined(BEYOND_SDL_FLAT)
// Like the current GL context, one per display. Only the main thread draws.
SDL_Renderer* current_renderer = nullptr;
SDL_Surface* current_surface = nullptr;
#endif

// The kinds of OpenGL to ask for, one after the other.
enum Kind { kEmbedded, kNormal, kAnyColours, kKinds };

#if defined(_WIN32) && !defined(BEYOND_XBOX)
// Some OpenGL drivers take a popup the size of the display straight to the screen. Windows then captures the last picture
// it saw before that, and its overlays disappear. Keep SDL's borderless desktop size and let it restore the frame on exit.
void keep_on_desktop(SDL_Window* window) {
    const HWND handle = handle_of(window);
    if (!handle) return;
    const LONG style = GetWindowLongW(handle, GWL_STYLE);
    if (!(style & WS_POPUP) || !SetWindowLongW(handle, GWL_STYLE, style & ~WS_POPUP)) return;
    SetWindowPos(handle, nullptr, 0, 0, 0, 0, SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}
#endif

// BEYOND_OPENGL, for tests and to look for errors in drivers
bool is_wanted(const char* word) {
    const char* const wanted = SDL_getenv("BEYOND_OPENGL");
    return wanted && std::strcmp(wanted, word) == 0;
}

void ask_for(int kind, bool has_alpha) {
    SDL_GL_ResetAttributes();
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_RETAINED_BACKING, 0);  // iOS would keep a copy of each picture for the next one, and we draw all of it anew
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 0);
    if (kind != kAnyColours) {
        for (const SDL_GLattr colour : {SDL_GL_RED_SIZE, SDL_GL_GREEN_SIZE, SDL_GL_BLUE_SIZE}) SDL_GL_SetAttribute(colour, 8);
    }
    if (has_alpha) SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 8);
    if (is_wanted("srgb")) SDL_GL_SetAttribute(SDL_GL_FRAMEBUFFER_SRGB_CAPABLE, 1);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, kind == kNormal ? 0 : SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, kind == kNormal ? 1 : 0);
}

// The desktop shows it in its bar. It knows the pictures of installed programs, but an AppImage mostly lies where the browser has put it.
void set_icon(SDL_Window* window, const std::string& file) {
    std::vector<uint8_t> contents;
    Pixels picture;
    if (file.empty() || !read_file(file, contents) || !read_png({contents.data(), contents.size()}, picture)) return;
    SDL_Surface* const icon = SDL_CreateRGBSurfaceWithFormatFrom(picture.rgba.data(), picture.width, picture.height, 32, picture.width * 4, SDL_PIXELFORMAT_RGBA32);
    if (icon) SDL_SetWindowIcon(window, icon);  // it copies the picture
    SDL_FreeSurface(icon);
}

// How far the picture has to be turned, from what the player says or, without a window system, from what Linux knows about the
// built-in display: its text console has to be turned as well.
int find_turn(bool portrait) {
    if (const char* wanted = SDL_getenv("BEYOND_TURN")) {
        const int degrees = std::atoi(wanted);
        return degrees == 90 || degrees == 180 || degrees == 270 ? degrees : 0;
    }
    const char* driver = SDL_GetCurrentVideoDriver();
    if (!driver || SDL_strcasecmp(driver, "KMSDRM") != 0) return 0;
    int quarters = 0;
    if (FILE* file = fopen("/sys/class/graphics/fbcon/rotate", "r")) {
        if (fscanf(file, "%d", &quarters) != 1) quarters = 0;
        fclose(file);
    }
    if (portrait) return quarters == 3 ? 270 : 90;
    return quarters == 2 ? 180 : 0;
}

#if defined(__EMSCRIPTEN__)
// The browser says both with the events of a real loss.
EM_JS(void, lose_for_a_moment, (), {
    const context = Module.canvas.getContext("webgl").getExtension("WEBGL_lose_context");
    context.loseContext();
    setTimeout(() => context.restoreContext(), 100);
});
#endif

}  // namespace

bool Window::open(const WindowSettings& settings, std::string& error) {
    settings_ = settings;
    hdr = settings.hdr;
    full_screen_ = settings.full_screen;
    // The hints of newer versions of SDL are given as text, older ones ignore them.
    SDL_SetHint("SDL_APP_NAME", settings.title.c_str());
    SDL_SetHint("SDL_WINDOWS_DPI_AWARENESS", "permonitorv2");
    SDL_SetHint("SDL_IOS_HIDE_HOME_INDICATOR", "2");  // a finger that comes from an edge belongs to the game, and only the second one to iOS
#if !defined(__EMSCRIPTEN__) && !defined(_WIN32) && !defined(__APPLE__)  // there it needs what the system lacks
    if (settings.hidden) SDL_setenv("SDL_VIDEODRIVER", "offscreen", 1);
#endif
    if (SDL_InitSubSystem(SDL_INIT_VIDEO) != 0) {
        error = std::string("SDL cannot start its video part: ") + SDL_GetError();
        return false;
    }
    SDL_DisableScreenSaver();
#if defined(BEYOND_SDL_FLAT)
    settings_.fixed = true;
    main_thread_ = SDL_ThreadID();
    hdr.never = true;
    hdr.wanted = false;
#if defined(BEYOND_SDL_SURFACE)
    current_surface = flat_surface(pixel_width_, pixel_height_);
    if (current_surface) current_renderer = SDL_CreateSoftwareRenderer(current_surface);
#else
#if defined(__vita__)
    constexpr int width = 960, height = 544;
#else
    SDL_DisplayMode display{};
    SDL_GetCurrentDisplayMode(0, &display);
    const int width = settings.width ? settings.width : display.w;
    const int height = settings.height ? settings.height : display.h;
#endif
    window_ = SDL_CreateWindow(settings.title.c_str(), SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, width, height, settings.hidden ? SDL_WINDOW_HIDDEN : 0);
    if (window_) current_renderer = SDL_CreateRenderer(window_, -1, SDL_RENDERER_TARGETTEXTURE | (settings.hidden ? 0 : SDL_RENDERER_PRESENTVSYNC));
#if defined(__vita__)
    SDL_RendererInfo driver{};
    if (current_renderer && (SDL_GetRendererInfo(current_renderer, &driver) || std::strcmp(driver.name, "VITA gxm") != 0)) {
        error = "SDL could not open the Vita GXM display";
        close();
        return false;
    }
#endif
#endif
    if (!current_renderer) {
        error = std::string("SDL cannot open the display: ") + SDL_GetError();
        close();
        return false;
    }
    watch_context(true);
    measure();
    show_pointer(false);
    return true;
#endif
    // Without a window system there is only the whole display.
    if (SDL_strcasecmp(SDL_GetCurrentVideoDriver(), "KMSDRM") == 0) settings_.full_screen = settings_.fixed = true;
#if defined(__IPHONEOS__)
    settings_.full_screen = settings_.fixed = true;  // the clock of a phone would lie over a window
#endif
    unsigned flags = SDL_WINDOW_OPENGL | SDL_WINDOW_ALLOW_HIGHDPI;
#if defined(__SWITCH__)
    settings_.full_screen = false;
    settings_.fixed = true;
#else
    flags |= SDL_WINDOW_RESIZABLE;
#endif
    if (settings.hidden) flags |= SDL_WINDOW_HIDDEN;
#if !defined(__EMSCRIPTEN__)  // the page decides there
    if (settings_.full_screen) flags |= SDL_WINDOW_FULLSCREEN_DESKTOP;
#endif
    turn_ = find_turn(false);  // measure() asks again when the window's form is known
    const int first = is_wanted("normal") || is_wanted("old") ? kNormal : kEmbedded;
    // Whether there is a window. The first that keeps the numbers of our shaders, and if every one bends them (window_curve.h) the first of all.
    const auto open_any = [&](bool may_bend) {
        int kind = first;
        while (kind < kKinds && !open_with(kind, flags, may_bend)) kind++;
        return kind < kKinds;
    };
    if (!open_any(false) && (curve_.state != WindowCurve::kOn || !open_any(true))) {
        error = std::string("there is no window with OpenGL ES 2: ") + SDL_GetError();
        close();
        return false;
    }
#if !defined(__EMSCRIPTEN__) && !defined(__ANDROID__)  // a page is lower while a keyboard covers it, and so is half of a phone's screen
    // Nobody pulls it to a few pixels. Nothing may count on that: a window manager that lays windows side by side does not ask
    if (!settings_.hidden && !settings_.fixed) SDL_SetWindowMinimumSize(window_, 320, 240);
#endif
#if defined(_WIN32)
    // Whoever has such a display and switches HDR on gets another context for it. That needs copies of all that is in this one, which nobody else shall pay for.
    const bool can = is_hdr_possible(), is_there = has_hdr_display(), is_ready = hdr.wanted && is_there && fits_hdr_context();
    may_change_ = !hdr.never && !is_ready && can && is_there;
    hdr.never = hdr.never || (!is_ready && !may_change_);
    log_line("HDR: %s", !can ? "this driver shares no pictures with Direct3D, so there is none" : is_there ? "a display has it switched on" : "no display has it switched on");
#else
    may_change_ = is_wanted("hdr") && (!hdr.wanted || hdr.is_away);
#endif
    set_waiting(true);
    watch_context(true);
    measure();
    if (settings.width > 0 && !settings_.full_screen && (whole_width() != settings.width || whole_height() != settings.height)) {
        // The system counts in larger units than pixels.
        const int across = turned() ? settings.height : settings.width, down = turned() ? settings.width : settings.height;
        SDL_SetWindowSize(window_, static_cast<int>(std::lround(static_cast<float>(across) / scale_x_)),
                          static_cast<int>(std::lround(static_cast<float>(down) / scale_y_)));
        measure();
    }
    set_icon(window_, app_image_icon());
    show_pointer(false);
    return true;
}

bool Window::open_with(int kind, unsigned flags, bool may_bend) {
    ask_for(kind, settings_.has_alpha);
    int across = settings_.width, down = settings_.height;
#if defined(__SWITCH__)
    across = kSwitchWidth, down = kSwitchHeight;
#endif
    if (across <= 0 || down <= 0) {
#if defined(__EMSCRIPTEN__)
        double page_width = 0, page_height = 0;
        emscripten_get_element_css_size("#canvas", &page_width, &page_height);
        across = std::max(1, static_cast<int>(page_width));
        down = std::max(1, static_cast<int>(page_height));
#else
        SDL_Rect room;
        if (SDL_GetDisplayUsableBounds(0, &room) != 0) room = {0, 0, 1280, 720};
        across = room.w * 3 / 4;
        down = room.h * 3 / 4;
#endif
    } else if (turned()) {
        std::swap(across, down);
    }
    window_ = SDL_CreateWindow(settings_.title.c_str(), SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, across, down, flags);
    if (!window_) return false;
#if defined(_WIN32) && !defined(BEYOND_XBOX)
    if (settings_.full_screen && !settings_.hidden) keep_on_desktop(window_);
#endif
    kind_ = kind;
    context_ = make_context();
    // A normal OpenGL may be too old to draw on surfaces.
    if (context_ && find_function("glGenFramebuffers")) {
        straighten();
        if (may_bend || curve_.state != WindowCurve::kOn) return true;
    }
    if (context_) SDL_GL_DeleteContext(context_);
    SDL_DestroyWindow(window_);
    context_ = nullptr;
    window_ = nullptr;
    return false;
}

// Of the kind that the window was opened for. On Windows an OpenGL ES can bring no light to a display that is brighter than white (hdr_windows.h), so whoever wants
// that and has such a display gets an ordinary one. Nothing changes for all others.
void* Window::make_context() {
    if (needs_normal_one()) {
        begin_hdr();
        ask_for(kNormal, settings_.has_alpha);
        if (void* const context = SDL_GL_CreateContext(window_)) return context;
        log_line("HDR: there is no ordinary OpenGL for it (%s)", SDL_GetError());
        hdr.never = true;
    }
    ask_for(kind_, settings_.has_alpha);
    return SDL_GL_CreateContext(window_);
}

bool Window::needs_normal_one() const {
    if (!hdr.wanted || hdr.never || hdr.is_away || kind_ == kNormal) return false;
#if defined(_WIN32)
    return look_at_hdr_display(window_).on;
#else
    return is_wanted("hdr");
#endif
}

bool Window::has_new_hdr() {
#if defined(BEYOND_XBOX)
    return false;
#elif defined(_WIN32)
    return true;
#else
    return is_wanted("hdr");
#endif
}

// Each new context begins by bending what is drawn, if its window is one that does.
void Window::straighten() {
#if !defined(__EMSCRIPTEN__)  // no browser has such a window, and each would write into its console that it does not know the question
    int is_curved = 0;
    SDL_GL_GetAttribute(SDL_GL_FRAMEBUFFER_SRGB_CAPABLE, &is_curved);  // on Windows what the driver has chosen, elsewhere what we have asked for
#if defined(_WIN32)
    constexpr bool kLooks = true;
#else
    constexpr bool kLooks = false;  // nobody gets there what nobody has asked for
#endif
    curve_ = WindowCurve::switch_off(find_function, is_curved != 0, kLooks);
#endif
}

void Window::close() {
#if defined(BEYOND_SDL_FLAT)
    if (current_renderer) {
        watch_context(false);
        SDL_DestroyRenderer(current_renderer);
        current_renderer = nullptr;
    }
#if defined(BEYOND_SDL_SURFACE)
    if (current_surface) close_flat_surface(current_surface);
    current_surface = nullptr;
#endif
#else
    if (window_) watch_context(false);
#endif
    if (context_) SDL_GL_DeleteContext(context_);
    if (window_) SDL_DestroyWindow(window_);
    if (SDL_WasInit(SDL_INIT_VIDEO)) SDL_QuitSubSystem(SDL_INIT_VIDEO);
    *this = {};
}

void* Window::find_function(const char* name) {
#if defined(BEYOND_SDL_FLAT)
    return std::strcmp(name, "SDL_Renderer") == 0 ? current_renderer : nullptr;
#else
    return SDL_GL_GetProcAddress(name);
#endif
}

void Window::set_waiting(bool waits) {
    waits_ = waits;
#if defined(BEYOND_SDL_FLAT)
    SDL_RenderSetVSync(current_renderer, waits ? 1 : 0);
#elif !defined(__EMSCRIPTEN__)  // the browser always sets the pace
    SDL_GL_SetSwapInterval(waits ? 1 : 0);
#endif
    changed_ = true;
}

void Window::swap() {
#if defined(BEYOND_SDL_FLAT)
    SDL_SetRenderTarget(current_renderer, nullptr);
    SDL_RenderPresent(current_renderer);
#if defined(BEYOND_SDL_SURFACE)
    present_flat_surface(current_surface);
#endif
#else
    SDL_GL_SwapWindow(window_);
#endif
}

// --- A lost context --------------------------------------------------------------------------------------------------

bool Window::can_lose_context() const {
#if defined(__ANDROID__) || defined(__EMSCRIPTEN__)
    constexpr bool kTakesAny = true;  // the system does, at any time
#else
    constexpr bool kTakesAny = false;
#endif
    return kTakesAny || settings_.loses || may_change_;
}

void Window::lose_context() {
    if (settings_.leaves) settings_.leaves();  // It mostly happens after that.
#if defined(__EMSCRIPTEN__)
    has_context_ = false;
    lose_for_a_moment();
#else
    if (is_wanted("changes")) kind_ = kind_ == kNormal ? kEmbedded : kNormal;  // as on Windows, when HDR is switched on
    SDL_GL_DeleteContext(context_);
    context_ = make_context();
    take_context();
#endif
}

// There is a new one.
void Window::take_context() {
    has_context_ = true;
    contexts_++;
    if (SDL_GL_GetCurrentContext()) straighten();
    set_waiting(waits_);
}

void Window::watch_context(bool on) {
    if (on) SDL_AddEventWatch(watch, this);
    else SDL_DelEventWatch(watch, this);
#if defined(__EMSCRIPTEN__)
    constexpr const char* kCanvas = "#canvas";
    // The browser only gives a new one if we say here that we wait for it.
    const em_webgl_context_callback lost = [](int, const void*, void* self) -> EM_BOOL {
        static_cast<Window*>(self)->has_context_ = false;
        return EM_TRUE;
    };
    const em_webgl_context_callback restored = [](int, const void*, void* self) -> EM_BOOL {
        // For the first one SDL has done that.
        for (const char* const name : {"OES_standard_derivatives", "KHR_parallel_shader_compile"}) {
            emscripten_webgl_enable_extension(emscripten_webgl_get_current_context(), name);
        }
        static_cast<Window*>(self)->take_context();
        return EM_TRUE;
    };
    emscripten_set_webglcontextlost_callback(kCanvas, this, EM_FALSE, on ? lost : nullptr);
    emscripten_set_webglcontextrestored_callback(kCanvas, this, EM_FALSE, on ? restored : nullptr);
#endif
}

// SDL calls this right when something happens. In the browser and on phones the program does not run any more once it has left the display.
int Window::watch(void* self, SDL_Event* event) {
    const Window& window = *static_cast<Window*>(self);
    const bool leaves = event->type == SDL_APP_WILLENTERBACKGROUND || (event->type == SDL_WINDOWEVENT && event->window.event == SDL_WINDOWEVENT_HIDDEN);
    if (!leaves || !window.has_context_ || !window.settings_.leaves) return 0;
    // Another thread may say it, and that has no context.
#if defined(BEYOND_SDL_FLAT)
    if (window.main_thread_ == SDL_ThreadID()) window.settings_.leaves();
#else
    if (SDL_GL_GetCurrentContext() == window.context_) window.settings_.leaves();
#endif
    return 0;
}

// Looks how large the window is now.
void Window::measure() {
    const int width_before = whole_width(), height_before = whole_height();
#if defined(BEYOND_SDL_FLAT)
    if (current_surface) {
        pixel_width_ = current_surface->w;
        pixel_height_ = current_surface->h;
    } else {
        SDL_GetWindowSize(window_, &pixel_width_, &pixel_height_);
    }
#elif defined(__SWITCH__)
    pixel_width_ = settings_.width, pixel_height_ = settings_.height;
    fit_switch(pixel_width_, pixel_height_);
#else
    int units_x = 0, units_y = 0;
    SDL_GetWindowSize(window_, &units_x, &units_y);
    SDL_GL_GetDrawableSize(window_, &pixel_width_, &pixel_height_);
    if (units_x > 0 && units_y > 0) {
        scale_x_ = static_cast<float>(pixel_width_) / static_cast<float>(units_x);
        scale_y_ = static_cast<float>(pixel_height_) / static_cast<float>(units_y);
    }
#endif
    turn_ = find_turn(pixel_height_ > pixel_width_);
    if (whole_width() != width_before || whole_height() != height_before) game_ = {0, 0, whole_width(), whole_height()};
    changed_ = true;
}

const TouchScreen& Window::touch_screen() {
    const uint32_t now = SDL_GetTicks();
    if (touch_screen_.width == whole_width() && touch_screen_.height == whole_height() && !SDL_TICKS_PASSED(now, next_look_)) {
        return touch_screen_;
    }
    next_look_ = now + 500;
    if (settings_.pretends) {
        touch_screen_ = settings_.touch;
    } else {
        touch_screen_.density = density();
        look_at_screen(touch_screen_);
    }
    touch_screen_.width = whole_width();
    touch_screen_.height = whole_height();
    return touch_screen_;
}

void Window::turn_phone() {
    int across = 0, down = 0;
    SDL_GetWindowSize(window_, &across, &down);
    SDL_SetWindowSize(window_, down, across);
    std::swap(settings_.touch.left, settings_.touch.top);
    std::swap(settings_.touch.right, settings_.touch.bottom);
    measure();
}

void Window::pull(int width, int height) {
    SDL_SetWindowSize(window_, width, height);
    measure();
}

void Window::end(bool by_player) {
    by_player_ = by_player && (by_player_ || !closing_);
    closing_ = true;
}

void Window::click_cross() {
    SDL_Event event{};
    event.type = SDL_WINDOWEVENT;
    event.window.event = SDL_WINDOWEVENT_CLOSE;
    event.window.timestamp = SDL_GetTicks();
    handle(event);
}

void Window::stay() {
    closing_ = by_player_ = false;
    if (settings_.hidden) return;
    if (SDL_GetWindowFlags(window_) & SDL_WINDOW_MINIMIZED) SDL_RestoreWindow(window_);
    SDL_RaiseWindow(window_);
}

// Pixels for one of the units that phones and web pages count in. Android and Windows give all sizes in pixels and say the display's
// density extra, on other systems SDL's units are those.
float Window::density() const {
#if defined(__ANDROID__) || defined(_WIN32)
#if defined(__ANDROID__)
    constexpr float kUsual = 160;
#else
    constexpr float kUsual = 96;
#endif
    float dots = 0;  // on an inch
    if (SDL_GetDisplayDPI(SDL_GetWindowDisplayIndex(window_), &dots, nullptr, nullptr) == 0 && dots > 0) return dots / kUsual;
#endif
    return scale_x_;
}

bool Window::take_change() {
    const bool changed = changed_;
    changed_ = false;
    return changed;
}

double Window::refresh_rate() const {
    SDL_DisplayMode mode;
    const int display = SDL_GetWindowDisplayIndex(window_);
    return display >= 0 && SDL_GetCurrentDisplayMode(display, &mode) == 0 ? mode.refresh_rate : 0;
}

void Window::set_full_screen(bool on) {
    if (on == full_screen_) return;
    full_screen_ = on;
#if !defined(__EMSCRIPTEN__)
    if (settings_.fixed || settings_.hidden) return;
    SDL_SetWindowFullscreen(window_, on ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
#if defined(_WIN32) && !defined(BEYOND_XBOX)
    if (on) keep_on_desktop(window_);
#endif
    measure();
#endif
}

bool Window::take_switch(const SDL_Event& event) {
    if (event.type != SDL_KEYDOWN || settings_.fixed || !has_windows()) return false;
    const SDL_Keysym& key = event.key.keysym;
    const bool enter = key.scancode == SDL_SCANCODE_RETURN || key.scancode == SDL_SCANCODE_KP_ENTER;
    if (key.scancode != SDL_SCANCODE_F11 && !(enter && (key.mod & KMOD_ALT))) return false;
    if (event.key.repeat == 0) set_full_screen(!full_screen_);
    return true;
}

int Window::x() const {
    int x = 0;
    SDL_GetWindowPosition(window_, &x, nullptr);
    return static_cast<int>(std::lround(static_cast<float>(x) * scale_x_));
}

int Window::y() const {
    int y = 0;
    SDL_GetWindowPosition(window_, nullptr, &y);
    return static_cast<int>(std::lround(static_cast<float>(y) * scale_y_));
}

std::vector<Display> Window::displays() const {
    std::vector<Display> displays;
    for (int i = 0; i < SDL_GetNumVideoDisplays(); i++) {
        SDL_Rect area;
        if (SDL_GetDisplayBounds(i, &area) != 0) continue;
        const auto across = [&](int units) { return static_cast<int>(std::lround(static_cast<float>(units) * scale_x_)); };
        const auto down = [&](int units) { return static_cast<int>(std::lround(static_cast<float>(units) * scale_y_)); };
        Display display{across(area.x), down(area.y), across(area.w), down(area.h)};
        if (turned()) std::swap(display.width, display.height);
        displays.push_back(display);
    }
    return displays;
}

Display Window::display() const {
    const std::vector<Display> all = displays();
    const int number = SDL_GetWindowDisplayIndex(window_);
    if (settings_.hidden || number < 0 || static_cast<size_t>(number) >= all.size()) return {0, 0, whole_width(), whole_height()};
    return all[static_cast<size_t>(number)];
}

void Window::show_pointer(bool on) {
    if (pointer_shown_ == on) return;
    pointer_shown_ = on;
    SDL_ShowCursor(on ? SDL_ENABLE : SDL_DISABLE);
}

void Window::catch_pointer(bool on) {
    if (pointer_caught_ == on || settings_.hidden) return;
    pointer_caught_ = on;
    SDL_SetRelativeMouseMode(on ? SDL_TRUE : SDL_FALSE);
}

// A pixel of OpenGL's window becomes a place in the picture that was turned while it was copied there.
void Window::to_window(float across, float down, float& x, float& y) const {
    const float right = static_cast<float>(pixel_width_), bottom = static_cast<float>(pixel_height_);
    switch (turn_) {
        case 90: x = down, y = right - across; break;
        case 180: x = right - across, y = bottom - down; break;
        case 270: x = bottom - down, y = across; break;
        default: x = across, y = down;
    }
}

void Window::move_pointer(int x, int y) {
    x += game_.x;
    y += game_.y;
    int across = x, down = y;
    if (turn_ == 90) across = pixel_width_ - y, down = x;
    if (turn_ == 180) across = pixel_width_ - x, down = pixel_height_ - y;
    if (turn_ == 270) across = y, down = pixel_height_ - x;
    SDL_WarpMouseInWindow(window_, static_cast<int>(static_cast<float>(across) / scale_x_),
                          static_cast<int>(static_cast<float>(down) / scale_y_));
}

// Gives the number of the button that the player chose, 0 for the first. -1 if there was no box.
int Window::show_box(const std::string& text, int buttons) {
    const SDL_MessageBoxButtonData both[] = {{SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, buttons == 1 ? "OK" : "No"},
                                             {SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 1, "Yes"}};
    const SDL_MessageBoxData box{SDL_MESSAGEBOX_INFORMATION, window_, settings_.title.c_str(), text.c_str(), buttons, both, nullptr};
    int chosen = -1;
    if (!window_ || settings_.hidden || SDL_ShowMessageBox(&box, &chosen) != 0) {
        log_line("%s", text.c_str());
        return -1;
    }
    return chosen;
}

void Window::show_message(const std::string& text) { show_box(text, 1); }
bool Window::ask(const std::string& question) { return show_box(question, 2) == 1; }

bool Window::focused() const {
#if defined(__ANDROID__) || defined(__IPHONEOS__)
    constexpr bool is_phone = true;
#else
    const bool is_phone = settings_.pretends;
#endif
    constexpr uint32_t kMoment = 500;
    return focused_ || (is_phone && visible_ && SDL_GetTicks() - lost_ < kMoment);
}

bool Window::may_load() const {
#if defined(__IPHONEOS__)
    return visible_;
#else
    return true;
#endif
}

void Window::handle(const SDL_Event& event) {
    switch (event.type) {
        case SDL_QUIT: {
            // SDL says this by itself right after the last window was closed. Alone it comes from the system, but on a Mac also from Command and Q.
            constexpr uint32_t kMoment = 100;
            if (closed_ != 0 && event.quit.timestamp - closed_ < kMoment) break;
#if defined(__APPLE__)
            end(true);
#else
            end(false);
#endif
            break;
        }
#if !defined(__IPHONEOS__)  // It ends the app by itself then. Everything is stored since the player has looked away, and the rest would need OpenGL
        case SDL_APP_TERMINATING: end(false); break;
#endif
        case SDL_APP_WILLENTERBACKGROUND:
            visible_ = false;
            log_line("%s", kAppRests);
            break;
        case SDL_APP_DIDENTERFOREGROUND:
            ++returns_;
            visible_ = true;
            changed_ = true;
            if (!closing_) log_line("The app is back.");  // otherwise it only wakes up to end
            break;
#if defined(BEYOND_SDL_FLAT)
        case SDL_RENDER_DEVICE_RESET: end(false); break;  // no replacement context to load into
#else
        case SDL_RENDER_DEVICE_RESET:  // Android's old context did not outlive the pause, and SDL has made a new one
            context_ = SDL_GL_GetCurrentContext();
            take_context();
            break;
#endif
        case SDL_WINDOWEVENT:
            switch (event.window.event) {
                case SDL_WINDOWEVENT_FOCUS_GAINED: focused_ = true; break;
                case SDL_WINDOWEVENT_FOCUS_LOST:
                    focused_ = false;
                    lost_ = SDL_GetTicks();
                    break;
                case SDL_WINDOWEVENT_MINIMIZED:
                case SDL_WINDOWEVENT_HIDDEN:
                    visible_ = settings_.hidden;
                    break;
                case SDL_WINDOWEVENT_RESTORED:
                case SDL_WINDOWEVENT_SHOWN:
#if defined(_WIN32) && !defined(BEYOND_XBOX)
                    // SDL sets its fullscreen style again when it brings a minimised window back.
                    if (full_screen_ && !settings_.hidden) keep_on_desktop(window_);
#endif
                    [[fallthrough]];
                case SDL_WINDOWEVENT_MAXIMIZED:
                case SDL_WINDOWEVENT_EXPOSED:
                    visible_ = true;
                    break;
                case SDL_WINDOWEVENT_SIZE_CHANGED: measure(); break;
                case SDL_WINDOWEVENT_MOVED: changed_ = true; break;  // perhaps to another display
                case SDL_WINDOWEVENT_CLOSE:
                    closed_ = std::max<uint32_t>(event.window.timestamp, 1);
                    end(true);
                    break;
                default: break;
            }
            break;
        default: break;
    }
}

}  // namespace beyond
