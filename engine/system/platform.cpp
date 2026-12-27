#include "system/platform.h"

#include <SDL.h>

#include <cmath>
#if defined(__EMSCRIPTEN__)
#include <emscripten.h>
#endif
#if defined(_WIN32)
#include <fcntl.h>
#include <io.h>
#else
#include <unistd.h>
#endif

#if defined(__ANDROID__)
#include "system/activity.h"
#endif
#include "system/touch_controls.h"

namespace beyond {

namespace {

std::string first_locale(bool region) {
    SDL_Locale* locales = SDL_GetPreferredLocales();
    if (!locales) return {};
    const char* text = region ? locales[0].country : locales[0].language;
    std::string result = text ? text : "";
    SDL_free(locales);
    return result;
}

#if defined(__EMSCRIPTEN__)

EM_JS(int, matches, (const char* question), { return matchMedia(UTF8ToString(question)).matches; });

// Only CSS knows the covered edges, so an element that nobody sees takes them as its padding. In CSS pixels.
EM_JS(double, covered_edge, (const char* side), {
    let probe = Module.beyondEdges;
    if (!probe) {
        probe = Module.beyondEdges = document.createElement("div");
        probe.style.position = "fixed";
        probe.style.visibility = "hidden";
        for (const name of ["left", "top", "right", "bottom"]) probe.style.setProperty("padding-" + name, "env(safe-area-inset-" + name + ")");
        document.body.append(probe);
    }
    return parseFloat(getComputedStyle(probe).getPropertyValue("padding-" + UTF8ToString(side))) || 0;
});

// By an element that nobody sees, because the newer way answers only later. It must not open the keyboard of a phone.
EM_JS(int, copy_in_page, (const char* text), {
    const before = document.activeElement;
    const field = document.createElement("textarea");
    field.value = UTF8ToString(text);
    field.readOnly = true;
    field.style.position = "fixed";
    field.style.opacity = "0";
    document.body.append(field);
    field.select();
    field.setSelectionRange(0, field.value.length);
    const done = document.execCommand("copy");
    field.remove();
    if (before) before.focus();
    return done;
});

EM_JS(int, name_host, (uint8_t* to, int most), {
    const text = new TextEncoder().encode(typeof location === "undefined" ? "" : location.hostname).subarray(0, most);
    HEAPU8.set(text, to);
    return text.length;
});

EM_JS(void, call_on_unsaved, (int unsaved), {
    if (Module["onUnsaved"]) Module["onUnsaved"](!!unsaved);
});

EM_JS(int, ask_for_chip, (uint8_t* to, int most), {
    const more = GLctx.getExtension("WEBGL_debug_renderer_info");
    const name = more && GLctx.getParameter(more.UNMASKED_RENDERER_WEBGL);
    const text = new TextEncoder().encode(name || "").subarray(0, most);
    HEAPU8.set(text, to);
    return text.length;
});

// As long as GameActivity.java does it.
EM_JS(void, vibrate, (double strength), {
    if (navigator.vibrate) navigator.vibrate(strength > 0 ? 20 + Math.round(110 * strength) : 0);
});

#endif

}  // namespace

std::string system_language() { return first_locale(false); }
std::string system_region() { return first_locale(true); }

bool show_box([[maybe_unused]] const std::string& title, [[maybe_unused]] const std::string& text, [[maybe_unused]] bool is_mistake) {
#if defined(__linux__) && (defined(__aarch64__) || defined(__arm__)) && !defined(__ANDROID__)
    return false;
#else
    return SDL_ShowSimpleMessageBox(is_mistake ? SDL_MESSAGEBOX_ERROR : SDL_MESSAGEBOX_INFORMATION, title.c_str(), text.c_str(), nullptr) == 0;
#endif
}

void open_page(const std::string& address) {
    if (address.compare(0, 8, "https://") == 0) SDL_OpenURL(address.c_str());
}

std::string host_of_page() {
#if defined(__EMSCRIPTEN__)
    uint8_t text[200];
    const int count = name_host(text, sizeof text);
    return std::string(text, text + count);
#else
    return {};
#endif
}

void tell_unsaved([[maybe_unused]] bool unsaved) {
#if defined(__EMSCRIPTEN__)
    call_on_unsaved(unsaved);
#endif
}

std::string environment(const std::string& name) {
    const char* text = SDL_getenv(name.c_str());
    return text ? text : "";
}

void set_environment(const std::string& name, const std::string& value) { SDL_setenv(name.c_str(), value.c_str(), 1); }

std::string clipboard() {
    char* text = SDL_GetClipboardText();
    std::string result = text ? text : "";
    SDL_free(text);
    return result;
}

bool set_clipboard(const std::string& text) {
    const bool kept = SDL_SetClipboardText(text.c_str()) == 0;
#if defined(__EMSCRIPTEN__)
    return kept && copy_in_page(text.c_str()) != 0;  // SDL only keeps it for the program itself there
#else
    return kept;
#endif
}

bool has_clipboard() {
#if defined(__ANDROID__) || defined(__IPHONEOS__) || defined(__EMSCRIPTEN__)
    return true;
#else
    return has_windows();
#endif
}

std::string hidden_chip_name() {
#if defined(__EMSCRIPTEN__)
    uint8_t text[200];
    const int count = ask_for_chip(text, sizeof text);
    return std::string(text, text + count);
#else
    return {};
#endif
}

bool made_for_fingers() {
#if defined(__ANDROID__) || defined(__IPHONEOS__)
    return SDL_GetNumTouchDevices() > 0;  // a television has none
#elif defined(__EMSCRIPTEN__)
    return matches("(pointer: coarse)") != 0;
#else
    return false;
#endif
}

bool has_buttons_beside_screen() {
#if defined(__SWITCH__)
    return true;
#else
    return false;
#endif
}

bool has_windows() {
    // Linux with another processor is a handheld
#if defined(_WIN32) || defined(__MACOSX__) || (defined(__linux__) && defined(__x86_64__) && !defined(__ANDROID__))
    const char* driver = SDL_GetCurrentVideoDriver();
    return driver && SDL_strcasecmp(driver, "KMSDRM") != 0;
#else
    return false;
#endif
}

void look_at_screen([[maybe_unused]] TouchScreen& screen) {
#if defined(__ANDROID__)
    const Activity activity;
    const jmethodID method = activity.find("safeInsets", "()[I");
    const jintArray found = method ? static_cast<jintArray>(activity.java->CallObjectMethod(activity.self, method)) : nullptr;
    if (!found) return;
    jint edges[4] = {};
    if (activity.java->GetArrayLength(found) == 4) activity.java->GetIntArrayRegion(found, 0, 4, edges);
    activity.java->DeleteLocalRef(found);
    screen.left = edges[0], screen.top = edges[1], screen.right = edges[2], screen.bottom = edges[3];
#elif defined(__EMSCRIPTEN__)
    const auto pixels = [&](const char* side) { return static_cast<int>(std::lround(covered_edge(side) * screen.density)); };
    screen.left = pixels("left"), screen.top = pixels("top"), screen.right = pixels("right"), screen.bottom = pixels("bottom");
    screen.still = matches("(prefers-reduced-motion: reduce)") != 0;
#endif
}

std::vector<int> take_pad_keys() {
    std::vector<int> keys;
#if defined(__ANDROID__)
    const Activity activity;
    const jmethodID method = activity.find("padKeys", "()[I");
    const jintArray found = method ? static_cast<jintArray>(activity.java->CallObjectMethod(activity.self, method)) : nullptr;
    if (!found) return keys;
    keys.resize(static_cast<size_t>(activity.java->GetArrayLength(found)));
    activity.java->GetIntArrayRegion(found, 0, static_cast<jsize>(keys.size()), keys.data());
    activity.java->DeleteLocalRef(found);
#endif
    return keys;
}

void pulse([[maybe_unused]] double strength) {
#if defined(__ANDROID__)
    const Activity activity;
    if (const jmethodID method = activity.find("pulse", "(D)V")) activity.java->CallVoidMethod(activity.self, method, strength);
#elif defined(__EMSCRIPTEN__)
    vibrate(strength);
#endif
}

void print_line(std::string_view text) {
#if defined(__ANDROID__)
    SDL_Log("%.*s", static_cast<int>(text.size()), text.data());
#else
    fwrite(text.data(), 1, text.size(), stdout);
    fputc('\n', stdout);
    fflush(stdout);
#endif
}

FILE* take_standard_output() {
    fflush(stdout);
#if defined(_WIN32)
    const int own = _dup(_fileno(stdout));
    if (own < 0) return nullptr;
    _dup2(_fileno(stderr), _fileno(stdout));
    _setmode(own, _O_BINARY);  // otherwise a 10 becomes a 13 and a 10
    return _fdopen(own, "wb");
#else
    const int own = dup(fileno(stdout));
    if (own < 0) return nullptr;
    dup2(fileno(stderr), fileno(stdout));
    return fdopen(own, "wb");
#endif
}

}  // namespace beyond
