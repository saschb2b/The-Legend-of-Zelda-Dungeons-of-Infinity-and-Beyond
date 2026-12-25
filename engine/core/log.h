// Messages for people. The standard output belongs to the results that a command asks for, so these go to the error output, and into
// a file as soon as the program has one for them. An Android app has no error output, there `adb logcat -s beyond` shows them.
#pragma once

#include <cstdarg>
#include <cstdio>
#if defined(__ANDROID__)
#include <android/log.h>
#endif

namespace beyond {

// That file, nullptr without one. Whoever sets it owns it.
inline FILE*& log_file() {
    static FILE* file = nullptr;
    return file;
}

// A log that needs no attention has the first of these, because the program ended as it should, or the second one is its last line, because
// phones end an app in the background without a word. After any other end the next start says so (app/home.h).
constexpr const char* kProgramEnds = "The program ends.";
constexpr const char* kAppRests = "The app is in the background.";
constexpr const char* kCrashes = "The program has crashed";  // with more behind it. The system lets us write that much

// Writes one line, with a format like printf and without a line break at its end.
#if defined(__MINGW_PRINTF_FORMAT)  // Windows has two kinds of formats, and only one of them knows %zu. This is the one in use
__attribute__((format(__MINGW_PRINTF_FORMAT, 1, 2)))
#elif defined(__GNUC__)
__attribute__((format(printf, 1, 2)))
#endif
inline void log_line(const char* format, ...) {
    FILE* const files[] = {stderr, log_file()};
    for (FILE* const to : files) {
        if (!to) continue;
        va_list arguments;
        va_start(arguments, format);
        vfprintf(to, format, arguments);
        va_end(arguments);
        fputc('\n', to);
        fflush(to);  // a program that crashes would take it along
    }
#if defined(__ANDROID__)
    va_list arguments;
    va_start(arguments, format);
    __android_log_vprint(ANDROID_LOG_INFO, "beyond", format, arguments);
    va_end(arguments);
#endif
}

}  // namespace beyond
