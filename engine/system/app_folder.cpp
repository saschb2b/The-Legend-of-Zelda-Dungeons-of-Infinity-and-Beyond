#include "system/app_folder.h"

#include <SDL.h>

#include <filesystem>
#include <system_error>

#include "system/files.h"
#include "system/platform.h"
#include "system/real_files.h"
#include "system/switch.h"
#include "system/vita.h"

namespace beyond {

namespace {

namespace fs = std::filesystem;

constexpr const char* kSaves = "/savedata";
#if defined(_WIN32) || defined(__APPLE__)
[[maybe_unused]] constexpr const char* kName = "Dungeons of Infinity and Beyond";
#else
[[maybe_unused]] constexpr const char* kName = "dungeons-of-infinity-and-beyond";
#endif

[[maybe_unused]] std::string without_end(std::string path) {
    while (path.size() > 1 && (path.back() == '/' || path.back() == '\\')) path.pop_back();
    return path;
}

bool exists(const std::string& path) {
    std::error_code unknown;
    return fs::exists(fs::u8path(path), unknown);
}

// Whether there is a sign of the game in a folder.
bool has_game(const std::string& folder) { return exists(folder + kSaves) || exists(folder + "/" + Files::kPackage); }

// Whether that game is 3.0.0-beta.1. Other programs may call their folder "beyond" too, and something in it "savedata".
bool has_beta(const std::string& folder) { return exists(folder + kSaves + "/Users") || exists(folder + "/" + Files::kPackage); }

// Where the player may keep things beside the program. On macOS that lies deep inside of its app, and what the player sees is the folder with the
// app. On the Switch all homebrew lies in one folder, and nobody wants our files among those of others. On iOS nobody can put anything there.
std::string folder_beside_program() {
#if defined(__SWITCH__) || defined(__WIIU__) || defined(__vita__) || defined(__IPHONEOS__)
    return {};
#else
    const std::string folder = program_folder();
    const size_t inside = folder.find(".app/Contents/");
    return inside == folder.npos ? folder : folder.substr(0, folder.rfind('/', inside) + 1);
#endif
}

std::string systems_place() {
#if defined(__SWITCH__)
    return kSwitchFolder;
#elif defined(__vita__)
    return kVitaFolder;
#elif defined(__WIIU__)
    // wut mounts the card here before main. The WUHB itself can be opened from a different directory.
    return std::string("fs:/vol/external01/wiiu/apps/") + kName;
#elif defined(__IPHONEOS__)
    return environment("HOME") + "/Documents";  // the player sees it in Files, under the name of the app
#else
    char* path = SDL_GetPrefPath("", kName);  // makes it, too
    const std::string place = path ? path : kName;
    SDL_free(path);
    return without_end(place);
#endif
}

// Gives what lies at `before` the name `now`, unless something has that already. If it cannot, `now` becomes the old name.
void rename_place(const std::string& before, std::string& now, std::string& told) {
    std::error_code problem, unknown;
    if (!exists(before) || (exists(now) && !fs::is_empty(fs::u8path(now), unknown))) return;
    fs::remove(fs::u8path(now), unknown);  // an empty folder
    fs::rename(fs::u8path(before), fs::u8path(now), problem);
    if (problem) {
        now = before;
        told = "What 3.0.0-beta.1 has left cannot get its new name, so it is used where it is: " + problem.message();
    } else if (told.empty()) {
        told = "What 3.0.0-beta.1 has left has got its new name";
    }
}

}  // namespace

bool by_launcher() { return !environment("RECOMPLAUNCHER").empty() || !environment("RECOMPLAUNCHER_DATA").empty(); }

std::string find_chosen_folder(const std::string& wanted, const std::string& beside_program) {
    if (!wanted.empty()) return without_end(wanted);
    if (const std::string data = environment("RECOMPLAUNCHER_DATA"); !data.empty()) return without_end(data);
    const std::string beside = without_end(beside_program);
    return !beside.empty() && has_game(beside) ? beside : std::string();
}

AppFolder find_app_folder(const std::string& wanted) {
    AppFolder folder;
    folder.path = find_chosen_folder(wanted, folder_beside_program());
    folder.given_by_system = folder.path.empty();
    if (folder.given_by_system) folder.path = systems_place();
    folder.saves = folder.path + kSaves;
    return folder;
}

std::string rename_places_of_beta(AppFolder& folder) {
#if defined(__WIIU__) || defined(__vita__)
    return {};  // No earlier releases here. Neighbouring folders belong to other applications.
#endif
    if (by_launcher()) return {};  // the folders beside this one can belong to other games
    const fs::path around = fs::u8path(folder.path).parent_path();
    const std::string on_pc = (around / "beyond").u8string(), on_handheld = (around / "zeldadoi-beyond").u8string();
    std::string told;
    if (folder.given_by_system && has_beta(on_pc)) rename_place(on_pc, folder.path, told);
    folder.saves = folder.path + kSaves;
    rename_place(folder.path + "/Saves/NovaAdventureStep", folder.saves, told);  // on Android
    if (!exists(on_handheld + "/beyond.aarch64")) return told;
    rename_place(on_handheld + kSaves, folder.saves, told);
    std::string game = folder.path + "/" + Files::kPackage;
    rename_place(on_handheld + "/" + Files::kPackage, game, told);
    return told;
}

std::string home_folder() {
#if defined(_WIN32)
    return environment("USERPROFILE");
#elif defined(__ANDROID__) || defined(__EMSCRIPTEN__) || defined(__SWITCH__) || defined(__WIIU__) || defined(__vita__)
    return {};
#else
    return environment("HOME");
#endif
}

}  // namespace beyond
