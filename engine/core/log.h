// Messages for people. The standard output belongs to the results that a command asks for, so these go to the error output.
#pragma once

#include <cstdarg>
#include <cstdio>

namespace beyond {

// Writes one line, with a format like printf and without a line break at its end.
#if defined(__MINGW_PRINTF_FORMAT)  // Windows has two kinds of formats, and only one of them knows %zu. This is the one in use
__attribute__((format(__MINGW_PRINTF_FORMAT, 1, 2)))
#elif defined(__GNUC__)
__attribute__((format(printf, 1, 2)))
#endif
inline void log_line(const char* format, ...) {
    va_list arguments;
    va_start(arguments, format);
    vfprintf(stderr, format, arguments);
    va_end(arguments);
    fputc('\n', stderr);
}

}  // namespace beyond
