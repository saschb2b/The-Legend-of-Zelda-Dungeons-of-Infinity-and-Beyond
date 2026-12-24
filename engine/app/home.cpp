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

// The game has its own setting for that (NovaOptions_Load), but reads it later, and then the window would change before the player's eyes.
static bool wants_window(const std::string& saves) {
    std::vector<uint8_t> file;
    if (!read_file(saves + "/options.ini", file)) return false;
    Ini settings;
    settings.read({reinterpret_cast<const char*>(file.data()), file.size()});
    const std::string* const full = settings.find("Display", "FullScreen");
    return full && std::strtod(full->c_str(), nullptr) != 1;
}

void Home::open(Options& options) {
    AppFolder folder = find_app_folder(options.data);
    std::string error;
    if (!make_folder(folder.path, error)) log_line("the folder %s cannot be made: %s", folder.path.c_str(), error.c_str());
    const std::string log = folder.path + "/log.txt";
    log_ = open_to_write(log, error);
    log_file() = log_;
    if (log_) options.log = log;
    const Device device = this_device();
    log_line("Dungeons of Infinity and Beyond %s, %s%s%s, in %s", version(), device.system.c_str(), device.name.empty() ? "" : ", ", device.name.c_str(),
             without_home(folder.path, home_folder()).c_str());
    if (options.saves.empty()) {
        bring_old_saves(folder, home_folder());
        options.saves = folder.saves;
    }
    options.folder = options.keep = folder.path;
    options.window = options.window || wants_window(options.saves);
}

Home::~Home() {
    if (!log_) return;
    log_file() = nullptr;
    fclose(log_);
}

}  // namespace beyond
