#include "app/home.h"

#include <cstdlib>
#include <string>
#include <string_view>
#include <vector>

#include "app/version.h"
#include "core/log.h"
#include "library/ini.h"
#include "system/app_folder.h"
#include "system/clock.h"
#include "system/device.h"
#include "system/real_files.h"

namespace beyond {

// The game has its own settings for that (NovaOptions_Load), but reads them later, and then the window would change before the player's eyes.
static void read_choices(Options& options) {
    std::vector<uint8_t> file;
    if (!read_file(options.saves + "/options.ini", file)) return;
    Ini settings;
    settings.read({reinterpret_cast<const char*>(file.data()), file.size()});
    const auto number = [&](const char* section, const char* key, double otherwise) {
        const std::string* const text = settings.find(section, key);
        return text ? std::strtod(text->c_str(), nullptr) : otherwise;
    };
    options.window = options.window || number("Display", "FullScreen", 1) != 1;
    options.hdr.wanted = number("Display", "HDR", 1) == 1;
    options.hdr.white = static_cast<float>(number("Display", "HDRWhite", 0));
    options.app_list = number("Preferences", "AppList", 1) == 1;
}

static std::string text_of(const std::string& log) {
    std::vector<uint8_t> file;
    read_file(log, file);
    return {file.begin(), file.end()};
}

// How a start ended, by its log, in one of the words of docs/STATISTICS.md. After the first two nobody has to look for a mistake.
static std::string end_of(const std::string& text) {
    const auto has = [&](const char* begin) { return text.find(std::string("\n") + begin) != std::string::npos; };
    std::string_view line;
    for (size_t at = 0; at < text.size() && line != kProgramEnds; at += line.size() + 1) line = std::string_view(text).substr(at, text.find('\n', at) - at);
    return line == kProgramEnds ? "ended" : line == kAppRests ? "closed" : has(kCrashes) ? "crash" : has(kStarted) ? "cut" : "early";
}

// Where it was then, and how, as it has said itself. Empty if it never came so far.
static std::string place_in(const std::string& text) {
    const std::string sign = std::string("\n") + kIsAt;
    const size_t at = text.rfind(sign), begin = at + sign.size();
    return at == std::string::npos ? std::string() : " It was at " + text.substr(begin, text.find('\n', begin) - begin) + ".";
}

// The other one may only just be ending.
bool Home::take_saves(const std::string& folder) {
    constexpr double kPatience = 2;  // seconds
    std::string unknown;
    make_folder(folder, unknown);
    for (const double end = Clock::now() + kPatience; !saves_.take(folder); Clock::sleep(0.05)) {
        if (Clock::now() > end) return false;
    }
    return true;
}

bool Home::open(Options& options, bool anyway) {
    home_ = home_folder();
    log_home() = &home_;
    AppFolder folder = find_app_folder(options.data);
    const std::string renamed = rename_places_of_beta(folder);
    if (options.saves.empty()) options.saves = folder.saves;
    // A test looks and a benchmark saves nothing. If both folders are the same, whoever loads the original needs its lock (app/arrival.h).
    const bool plays = !options.hidden && !options.benchmark && options.saves != folder.path;
    if (plays && !anyway && !take_saves(options.saves)) return false;
    std::string error;
    if (!make_folder(folder.path, error)) log_line("the folder %s cannot be made: %s", folder.path.c_str(), error.c_str());
    const std::string log = folder.path + "/log.txt", before = folder.path + "/log-before.txt";
    if (kRenamesInSteps) {
        end_renames(folder.path, false);
        end_renames(folder.saves, true);
    }
    const bool is_first = !rename_file(log, before, error);
    const std::string said = is_first ? std::string() : text_of(before);
    options.last_end = is_first ? "none" : end_of(said);
    const bool lost = !is_first && options.last_end != "ended" && options.last_end != "closed";
    const KnownEnd known = is_first ? KnownEnd() : known_end();
    // A phone may end what nobody looks at, for its memory. But nothing may break there either.
    const bool broke = options.last_end == "closed" && (known.word == "crash" || known.word == "hung");
    if ((lost || broke) && !known.word.empty()) options.last_end = known.word;
    options.crashed = options.last_end == "crash";
    log_ = open_to_write(log, error);
    log_file() = log_;
    if (log_) options.log = log;
    const Device device = this_device();
    log_line("Dungeons of Infinity and Beyond %s, %s%s%s, in %s", version(), device.system.c_str(), device.name.empty() ? "" : ", ", device.name.c_str(),
             folder.path.c_str());
    if (const std::string start = start_of_program(); !start.empty()) log_line("%s", start.c_str());
    if (lost) {
        options.log_before = before;
        log_line("The start before did not end by itself.%s What it said is in log-before.txt", place_in(said).c_str());
    }
    if (!known.text.empty()) log_line("The system says of its end: %s", known.text.c_str());
    if (!renamed.empty()) log_line("%s", renamed.c_str());
    if (anyway) log_line("Another program has these saves open. Nobody could be told, so this one goes on");
    options.folder = options.keep = folder.path;
    options.at_home = folder.given_by_system;
    read_choices(options);
    return true;
}

void Home::close() {
    leave_saves();
    log_home() = nullptr;
    if (!log_) return;
    log_file() = nullptr;
    fclose(log_);
    log_ = nullptr;
}

}  // namespace beyond
