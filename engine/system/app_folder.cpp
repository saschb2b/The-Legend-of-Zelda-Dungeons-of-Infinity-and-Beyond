#include "system/app_folder.h"

#include <SDL.h>

#include <filesystem>
#include <system_error>

#include "core/log.h"
#include "system/files.h"
#include "system/platform.h"
#include "system/real_files.h"

namespace beyond {

namespace {

namespace fs = std::filesystem;

#if defined(__ANDROID__)
constexpr const char* kSaves = "/Saves/NovaAdventureStep";  // where the app has always kept them
#else
constexpr const char* kSaves = "/savedata";
#endif

std::string without_end(std::string path) {
    while (path.size() > 1 && (path.back() == '/' || path.back() == '\\')) path.pop_back();
    return path;
}

bool exists(const std::string& path) {
    std::error_code unknown;
    return fs::exists(fs::u8path(path), unknown);
}

bool is_empty(const std::string& folder) {
    std::error_code problem;
    return !exists(folder) || fs::is_empty(fs::u8path(folder), problem);
}

// On macOS the program lies deep inside of its app. What the player sees is the folder with the app.
std::string folder_that_the_player_sees(std::string folder) {
    const size_t inside = folder.find(".app/Contents/");
    return inside == folder.npos ? folder : folder.substr(0, folder.rfind('/', inside) + 1);
}

}  // namespace

AppFolder choose_app_folder(const std::string& wanted, const std::string& beside_program, const std::string& systems_place) {
    AppFolder folder;
    const std::string beside = without_end(beside_program);
    if (!wanted.empty()) {
        folder.path = without_end(wanted);
    } else if (!beside.empty() && (exists(beside + "/savedata") || exists(beside + "/" + Files::kPackage))) {
        folder.path = beside;
    } else {
        folder.path = without_end(systems_place);
        folder.given_by_system = true;
    }
    folder.saves = folder.path + kSaves;
    return folder;
}

AppFolder find_app_folder(const std::string& wanted) {
    char* path = SDL_GetPrefPath("", "beyond");  // makes it, too
    const std::string systems_place = path ? path : "beyond";
    SDL_free(path);
    return choose_app_folder(wanted, folder_that_the_player_sees(program_folder()), systems_place);
}

std::string home_folder() {
#if defined(_WIN32)
    return environment("USERPROFILE");
#elif defined(__ANDROID__) || defined(__EMSCRIPTEN__)
    return {};
#else
    return environment("HOME");
#endif
}

void bring_old_saves(AppFolder& folder, const std::string& home) {
    const std::string old = home + "/Dungeons of Infinity and Beyond/savedata";
    if (!folder.given_by_system || home.empty() || is_empty(old) || !is_empty(folder.saves)) return;
    const fs::path from = fs::u8path(old), to = fs::u8path(folder.saves), unfinished = fs::u8path(folder.saves + ".new");
    std::error_code problem, unknown;
    fs::remove_all(unfinished, problem);
    if (!problem) fs::create_directories(to.parent_path(), problem);
    if (!problem) fs::copy(from, unfinished, fs::copy_options::recursive, problem);
    if (!problem) fs::remove(to, problem);  // an empty one
    if (!problem) fs::rename(unfinished, to, problem);
    if (!problem) {
        log_line("the saves in %s were copied", old.c_str());
        return;
    }
    log_line("the saves in %s cannot be copied, so they are used where they are: %s", old.c_str(), problem.message().c_str());
    fs::remove_all(unfinished, unknown);
    folder.saves = old;
}

}  // namespace beyond
