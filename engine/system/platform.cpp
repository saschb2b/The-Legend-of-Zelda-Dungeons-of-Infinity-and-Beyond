#include "system/platform.h"

#include <SDL.h>

#include <algorithm>
#include <cmath>
#include <utility>
#if defined(__EMSCRIPTEN__)
#include <emscripten.h>
#endif
#if defined(_WIN32)
#include <fcntl.h>
#include <io.h>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <unistd.h>
#endif

#if defined(__ANDROID__)
#include "system/activity.h"
#endif
#include "system/handheld_language.h"
#include "system/switch.h"
#include "system/touch_controls.h"

namespace beyond {

namespace {

#if defined(__EMSCRIPTEN__)

EM_JS(int, language_tags, (uint8_t* to, int most), {
    const tags = (navigator.languages || [navigator.language]).join(",");
    const text = new TextEncoder().encode(tags).subarray(0, most);
    HEAPU8.set(text, to);
    return text.length;
});

EM_JS(int, matches, (const char* question), { return typeof matchMedia === "function" && matchMedia(UTF8ToString(question)).matches; });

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

EM_JS(void, call_on_unsaved, (int unsaved, const char* file), {
    if (Module["onUnsaved"]) Module["onUnsaved"](!!unsaved, UTF8ToString(file));
});

EM_JS(void, call_on_in_game, (int in_game), {
    if (Module["onInGame"]) Module["onInGame"](!!in_game);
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

std::string system_language() {
    const std::vector<std::string> names = system_languages();
    return names.empty() ? std::string() : names.front().substr(0, names.front().find_first_of("-_.@"));
}

std::string system_region() {
    SDL_Locale* const locales = SDL_GetPreferredLocales();
    const std::string region = locales && locales->country ? locales->country : "";
    SDL_free(locales);
    return region;
}

std::vector<std::string> system_languages() {
    std::vector<std::string> names;
#if defined(__SWITCH__)
    if (const std::string name = switch_language(); !name.empty()) names.push_back(name);
#elif defined(__EMSCRIPTEN__) || defined(__ANDROID__)
    // SDL's pair of language and country can lose a script. Keep the whole tag and the order on the device.
#if defined(__EMSCRIPTEN__)
    uint8_t bytes[1024];
    const int size = language_tags(bytes, sizeof bytes);
    const std::string tags(reinterpret_cast<const char*>(bytes), static_cast<size_t>(size));
#else
    std::string tags;
    const Activity activity;
    if (const auto method = activity.find("languageTags", "()Ljava/lang/String;")) {
        const auto value = static_cast<jstring>(activity.java->CallObjectMethod(activity.self, method));
        if (value) {
            if (const char* text = activity.java->GetStringUTFChars(value, nullptr)) {
                tags = text;
                activity.java->ReleaseStringUTFChars(value, text);
            }
            activity.java->DeleteLocalRef(value);
        }
    }
#endif
    for (size_t at = 0; at < tags.size();) {
        const size_t end = std::min(tags.find(',', at), tags.size());
        if (end > at) names.push_back(tags.substr(at, end - at));
        at = end + 1;
    }
#elif defined(__linux__)
    // As all programs there do it (gettext): the first of these three that is set, and before it a whole list if somebody has one. C is the language of
    // machines, and SDL only knows two of the four.
    std::string whole;
    for (const char* const name : {"LC_ALL", "LC_MESSAGES", "LANG"}) {
        if (whole.empty()) whole = environment(name);
    }
    const bool is_for_machines = whole.empty() || whole == "C" || whole == "POSIX" || whole.compare(0, 2, "C.") == 0;
    whole = is_for_machines ? "" : environment("LANGUAGE") + ":" + whole;
    for (size_t at = 0; at < whole.size();) {
        const size_t end = std::min(whole.find(':', at), whole.size());
        if (end > at) names.push_back(whole.substr(at, end - at));
        at = end + 1;
    }
    add_handheld_language(names);
#else
    SDL_Locale* const locales = SDL_GetPreferredLocales();
    for (const SDL_Locale* one = locales; one && one->language; one++) names.push_back(std::string(one->language) + (one->country ? std::string("-") + one->country : ""));
    SDL_free(locales);
#endif
    return names;
}

bool show_box([[maybe_unused]] const std::string& title, [[maybe_unused]] const std::string& text, [[maybe_unused]] bool is_mistake) {
#if defined(__linux__) && (defined(__aarch64__) || defined(__arm__)) && !defined(__ANDROID__)
    return false;
#else
    return SDL_ShowSimpleMessageBox(is_mistake ? SDL_MESSAGEBOX_ERROR : SDL_MESSAGEBOX_INFORMATION, title.c_str(), text.c_str(), nullptr) == 0;
#endif
}

void open_page([[maybe_unused]] const std::string& address) {
#if !defined(BEYOND_XBOX)
    if (address.compare(0, 8, "https://") == 0) SDL_OpenURL(address.c_str());
#endif
}

bool open_app_settings() {
#ifdef __IPHONEOS__
    return SDL_OpenURL("app-settings:") == 0;
#else
    return false;
#endif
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

void tell_unsaved([[maybe_unused]] bool unsaved, [[maybe_unused]] const std::string& file) {
#if defined(__EMSCRIPTEN__)
    call_on_unsaved(unsaved, file.c_str());
#endif
}

void tell_in_game([[maybe_unused]] bool in_game) {
#if defined(__EMSCRIPTEN__)
    static bool told = false;
    if (std::exchange(told, in_game) != in_game) call_on_in_game(in_game);
#endif
}

std::string environment(const std::string& name) {
    const char* text = SDL_getenv(name.c_str());
    return text ? text : "";
}

#if !defined(__APPLE__)  // Apple asks its frameworks in calm.mm
int calm_picture() {
#if defined(__EMSCRIPTEN__)
    return matches("(prefers-reduced-motion: reduce)") != 0 ? 1 : 0;
#elif defined(__ANDROID__)
    const Activity activity;
    const jmethodID method = activity.find("reduceMotion", "()Z");
    return method && activity.java->CallBooleanMethod(activity.self, method) == JNI_TRUE && !activity.java->ExceptionCheck() ? 1 : 0;
#elif defined(_WIN32) && !defined(BEYOND_XBOX)
    BOOL animations = TRUE;
    return SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &animations, 0) && !animations ? 1 : 0;
#else
    return 0;
#endif
}
#endif

bool can_quit() {
#if defined(__IPHONEOS__)
    return false;
#else
    return environment("BEYOND_CAN_QUIT") != "0";
#endif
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
#if defined(__SWITCH__) || defined(__WIIU__) || defined(__3DS__) || defined(__vita__)
    return true;
#elif defined(__ANDROID__)
    const Activity activity;
    const jmethodID method = activity.find("hasLetterKeys", "()Z");
    return method && activity.java->CallBooleanMethod(activity.self, method);
#else
    return false;
#endif
}

int set_rotation([[maybe_unused]] int direction) {
#if defined(__ANDROID__)
    const Activity activity;
    if (const jmethodID method = activity.find("setRotation", "(I)I")) {
        const int chosen = activity.java->CallIntMethod(activity.self, method, direction);
        if (!activity.java->ExceptionCheck()) return chosen;
    }
#endif
    return -1;
}

bool has_windows() {
    // Linux with another processor is a handheld
#if (defined(_WIN32) && !defined(BEYOND_XBOX)) || defined(__MACOSX__) || (defined(__linux__) && defined(__x86_64__) && !defined(__ANDROID__))
    const char* driver = SDL_GetCurrentVideoDriver();
    return driver && SDL_strcasecmp(driver, "KMSDRM") != 0;
#else
    return false;
#endif
}

#if !defined(__IPHONEOS__)  // ios.mm

void look_at_screen(TouchScreen& screen) {
    screen.still = (calm_picture() & 1) != 0;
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
#endif
}

void pulse([[maybe_unused]] double strength) {
#if defined(__ANDROID__)
    const Activity activity;
    if (const jmethodID method = activity.find("pulse", "(D)V")) activity.java->CallVoidMethod(activity.self, method, strength);
#elif defined(__EMSCRIPTEN__)
    vibrate(strength);
#endif
}

#endif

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
#if defined(__vita__)
    return nullptr;  // There is no second file descriptor for a command-line film.
#elif defined(_WIN32)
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
