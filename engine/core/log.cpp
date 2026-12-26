#include "core/log.h"

#include <cstdarg>
#if defined(__ANDROID__)
#include <android/log.h>
#endif

namespace beyond {

namespace {

// Windows takes C:\Users\Link and c:/users/link for the same.
char plain(char letter) {
    if (letter == '\\') return '/';
    return letter >= 'A' && letter <= 'Z' ? static_cast<char>(letter + 32) : letter;
}

// Letters and figures. A letter that no English word has takes several bytes, all of them with the highest bit.
bool in_name(char letter) {
    const char small = plain(letter);
    return (small >= 'a' && small <= 'z') || (small >= '0' && small <= '9') || static_cast<signed char>(small) < 0;
}

// Whether a name or a path stands there, and not the beginning of a longer one.
bool stands_at(std::string_view text, size_t at, std::string_view words) {
    if (text.size() - at < words.size()) return false;
    for (size_t i = 0; i < words.size(); i++) {
        if (plain(text[at + i]) != plain(words[i])) return false;
    }
    return at + words.size() == text.size() || !in_name(text[at + words.size()]);
}

struct Found {
    size_t at = std::string_view::npos, size = 0;
};

// The next place from `at` on that says the home folder, or its name in another path. This needs no memory: a program that crashes has none.
Found find_home(std::string_view text, size_t at, std::string_view home) {
    while (home.size() > 1 && plain(home.back()) == '/') home.remove_suffix(1);
    if (home.size() < 2) return {};
    const std::string_view name = home.substr(home.find_last_of("/\\") + 1);
    for (; at < text.size(); at++) {
        if ((at == 0 || !in_name(text[at - 1])) && stands_at(text, at, home)) return {at, home.size()};
        if (at > 0 && plain(text[at - 1]) == '/' && stands_at(text, at, name)) return {at, name.size()};
    }
    return {};
}

void write(const char* line) {
    FILE* const files[] = {stderr, log_file()};
    for (FILE* const to : files) {
        if (!to) continue;
        fputs(line, to);
        fputc('\n', to);
        fflush(to);  // a program that crashes would take it along
    }
#if defined(__ANDROID__)
    __android_log_write(ANDROID_LOG_INFO, "beyond", line);
#endif
}

}  // namespace

std::string without_home(std::string_view text, std::string_view home) {
    std::string result;
    size_t begin = 0;
    for (Found found; (found = find_home(text, begin, home)).size > 0; begin = found.at + found.size) {
        result += text.substr(begin, found.at - begin);
        result += '~';
    }
    return result += text.substr(begin);
}

void log_line(const char* format, ...) {
    char text[500];
    std::string all;  // of a longer one
    const char* line = text;
    va_list arguments;
    va_start(arguments, format);
    const int size = vsnprintf(text, sizeof text, format, arguments);
    va_end(arguments);
    if (size >= static_cast<int>(sizeof text)) {
        all.resize(static_cast<size_t>(size));
        va_start(arguments, format);
        vsnprintf(all.data(), all.size() + 1, format, arguments);
        va_end(arguments);
        line = all.c_str();
    }
    if (log_home() && find_home(line, 0, *log_home()).size > 0) {
        all = without_home(line, *log_home());
        line = all.c_str();
    }
    write(line);
}

}  // namespace beyond
