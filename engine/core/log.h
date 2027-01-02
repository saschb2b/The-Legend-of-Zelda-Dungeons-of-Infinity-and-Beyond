// Messages for people. The standard output belongs to the results that a command asks for, so these go to the error output, and into
// a file as soon as the program has one for them. An Android app has no error output, there `adb logcat -s beyond` shows them.
#pragma once

#include <cstdio>
#include <string>
#include <string_view>

namespace beyond {

// That file, nullptr without one. Whoever sets it owns it.
inline FILE*& log_file() {
    static FILE* file = nullptr;
    return file;
}

// The player's home folder, nullptr without one. Whoever sets it owns it. From then on "~" stands for it in every line, because players send us
// that file, and the name of the folder is mostly their own.
inline const std::string*& log_home() {
    static const std::string* home = nullptr;
    return home;
}

// A text in which "~" stands for the player's home folder, and for the name of that folder in other paths, like those of USB sticks.
std::string without_home(std::string_view text, std::string_view home);

// Before the first picture for a display with HDR, and when it has taken so many that nothing can be wrong (app/hdr_picture.h). If a log ends between the
// two, that was the reason, and the next start goes without.
constexpr const char* kHdrBegins = "HDR begins";
constexpr const char* kHdrHolds = "HDR has held for 600 pictures";
// The same for the display options of a player (app/display_trial.h), with those that they have chosen behind the first one.
constexpr const char* kDisplayBegins = "The display options that somebody has chosen:";
constexpr const char* kDisplayHolds = "The display options have held for 600 pictures";

// A log that needs no attention has the first of these, because the program ended as it should, or the second one is its last line, because
// phones end an app in the background without a word. After any other end the next start says so (app/home.h).
constexpr const char* kStarted = "The start: ";  // with more behind it, when the game shows its first picture
constexpr const char* kProgramEnds = "The program ends.";
constexpr const char* kAppRests = "The app is in the background.";
constexpr const char* kCrashes = "The program has crashed";  // with more behind it. The system lets us write that much
constexpr const char* kIsAt = "Now at ";                     // with the place behind it, and all that the next start wants to know if this is the last one

// Writes one line, with a format like printf and without a line break at its end.
#if defined(__MINGW_PRINTF_FORMAT)  // Windows has two kinds of formats, and only one of them knows %zu. This is the one in use
__attribute__((format(__MINGW_PRINTF_FORMAT, 1, 2)))
#elif defined(__GNUC__)
__attribute__((format(printf, 1, 2)))
#endif
void log_line(const char* format, ...);

}  // namespace beyond
