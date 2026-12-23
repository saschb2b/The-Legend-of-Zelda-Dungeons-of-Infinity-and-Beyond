#include "system/platform.h"

#include <SDL.h>

#include <cstdio>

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

}  // namespace

std::string system_language() { return first_locale(false); }
std::string system_region() { return first_locale(true); }

std::string environment(const std::string& name) {
    const char* text = SDL_getenv(name.c_str());
    return text ? text : "";
}

std::string clipboard() {
    char* text = SDL_GetClipboardText();
    std::string result = text ? text : "";
    SDL_free(text);
    return result;
}

void set_clipboard(const std::string& text) { SDL_SetClipboardText(text.c_str()); }

void print_line(std::string_view text) {
#if defined(__ANDROID__)
    SDL_Log("%.*s", static_cast<int>(text.size()), text.data());
#else
    fwrite(text.data(), 1, text.size(), stdout);
    fputc('\n', stdout);
    fflush(stdout);
#endif
}

}  // namespace beyond
