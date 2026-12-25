#include "app/home.h"

#include <cstdlib>
#include <string>
#include <string_view>
#include <vector>

#include "app/version.h"
#include "core/log.h"
#include "library/device_report.h"
#include "library/ini.h"
#include "system/app_folder.h"
#include "system/device.h"
#include "system/real_files.h"

namespace beyond {

// The game has its own settings for that (NovaOptions_Load), but reads them later, and then the window would change before the player's eyes.
static void read_choices(Options& options) {
    std::vector<uint8_t> file;
    if (!read_file(options.saves + "/options.ini", file)) return;
    Ini settings;
    settings.read({reinterpret_cast<const char*>(file.data()), file.size()});
    const auto number = [&](const char* key, double otherwise) {
        const std::string* const text = settings.find("Display", key);
        return text ? std::strtod(text->c_str(), nullptr) : otherwise;
    };
    options.window = options.window || number("FullScreen", 1) != 1;
    options.hdr.wanted = number("HDR", 1) == 1;
    options.hdr.white = static_cast<float>(number("HDRWhite", 0));
}

static std::string text_of(const std::string& log) {
    std::vector<uint8_t> file;
    read_file(log, file);
    return {file.begin(), file.end()};
}

static bool has_crashed(const std::string& log) { return text_of(log).find(std::string("\n") + kCrashes) != std::string::npos; }

// Whether a log says that nobody has to look for a mistake.
static bool ended_well(const std::string& log) {
    const std::string text = text_of(log);
    std::string_view line;
    for (size_t at = 0; at < text.size() && line != kProgramEnds; at += line.size() + 1) line = std::string_view(text).substr(at, text.find('\n', at) - at);
    return line == kProgramEnds || line == kAppRests;
}

void Home::open(Options& options) {
    AppFolder folder = find_app_folder(options.data);
    const std::string renamed = rename_places_of_beta(folder);
    std::string error;
    if (!make_folder(folder.path, error)) log_line("the folder %s cannot be made: %s", folder.path.c_str(), error.c_str());
    const std::string log = folder.path + "/log.txt", before = folder.path + "/log-before.txt";
    if (kRenamesInSteps) {
        end_renames(folder.path, false);
        end_renames(folder.saves, true);
    }
    const bool lost = rename_file(log, before, error) && !ended_well(before);
    options.crashed = lost && has_crashed(before);
    log_ = open_to_write(log, error);
    log_file() = log_;
    if (log_) options.log = log;
    const Device device = this_device();
    log_line("Dungeons of Infinity and Beyond %s, %s%s%s, in %s", version(), device.system.c_str(), device.name.empty() ? "" : ", ", device.name.c_str(),
             without_home(folder.path, home_folder()).c_str());
    if (const std::string start = start_of_program(); !start.empty()) log_line("%s", without_home(start, home_folder()).c_str());
    if (lost) {
        options.log_before = before;
        log_line("The start before did not end by itself. What it said is in log-before.txt");
    }
    if (!renamed.empty()) log_line("%s", renamed.c_str());
    if (options.saves.empty()) options.saves = folder.saves;
    options.folder = options.keep = folder.path;
    read_choices(options);
}

void Home::close() {
    if (!log_) return;
    log_file() = nullptr;
    fclose(log_);
    log_ = nullptr;
}

}  // namespace beyond
