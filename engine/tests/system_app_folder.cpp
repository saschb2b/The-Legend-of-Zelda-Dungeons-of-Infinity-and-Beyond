// Finds the folder of the app, and the saves that earlier versions kept elsewhere.
//
//   test_system_app_folder [FOLDER]    tries it in FOLDER/test_system_app_folder.tmp
#include "system/app_folder.h"

#include <filesystem>

#include "system/files.h"
#include "tests/archives.h"
#include "tests/system_checks.h"

using namespace beyond;
namespace fs = std::filesystem;

namespace {

void check_choice(const fs::path& root) {
    const std::string system = (root / "system/").u8string(), system_saves = (root / "system/savedata").u8string();
    const auto choose = [&](const std::string& wanted, const fs::path& program) {
        return choose_app_folder(wanted, program.empty() ? std::string() : program.u8string() + "/", system);
    };
    const fs::path empty = root / "empty", with_saves = root / "saves", with_game = root / "game";
    fs::create_directories(empty);
    fs::create_directories(with_saves / "savedata");
    fs::create_directories(with_game);
    write_file((with_game / "zeldadoi.port").u8string(), bytes_of("x"));

    AppFolder folder = choose("", empty);
    check(folder.saves == system_saves && folder.given_by_system, "nothing beside the program: " + folder.saves);
    check(choose("", {}).saves == system_saves, "a system that does not say where the program lies");
    folder = choose("", with_saves);
    check(folder.path == with_saves.u8string() && fs::u8path(folder.saves) == with_saves / "savedata" && !folder.given_by_system, "saves beside it");
    check(choose("", with_game).path == with_game.u8string(), "the game beside it");
    folder = choose((root / "mine/").u8string(), with_game);
    check(folder.path == (root / "mine").u8string() && !folder.given_by_system, "the player's own folder comes first: " + folder.path);
    check(!fs::exists(root / "mine"), "nothing is made by looking");
    check(choose("/", with_game).path == "/", "the top of all");
}

void check_old_saves(const fs::path& root) {
    const fs::path home = root / "home", old = home / "Dungeons of Infinity and Beyond/savedata";
    fs::create_directories(old / "run");
    write_file((old / "save.ini").u8string(), bytes_of("old"));
    write_file((old / "run/deep").u8string(), bytes_of("deep"));
    const auto folder_at = [&](const char* name) { return choose_app_folder("", "", (root / name).u8string()); };
    const auto read = [](const std::string& path) {
        const std::vector<uint8_t> bytes = read_file(path);
        return std::string(bytes.begin(), bytes.end());
    };

    AppFolder folder = folder_at("first");
    bring_old_saves(folder, home.u8string());
    check(folder.saves == (root / "first/savedata").u8string() && read(folder.saves + "/save.ini") == "old" && read(folder.saves + "/run/deep") == "deep",
          "they are copied");
    check(read((old / "save.ini").u8string()) == "old", "and stay where they were");
    write_file(folder.saves + "/save.ini", bytes_of("new"));
    bring_old_saves(folder, home.u8string());
    check(read(folder.saves + "/save.ini") == "new", "once");

    folder = folder_at("second");
    fs::create_directories(folder.saves);
    fs::create_directories(folder.saves + ".new/half");  // of a program that was ended in the middle
    bring_old_saves(folder, home.u8string());
    check(read(folder.saves + "/save.ini") == "old" && !fs::exists(folder.saves + "/half") && !fs::exists(folder.saves + ".new"), "into an empty folder");

    folder = choose_app_folder((root / "third").u8string(), "", "");
    bring_old_saves(folder, home.u8string());
    check(!fs::exists(root / "third"), "not into a folder that the player has chosen");
    folder = folder_at("fourth");
    bring_old_saves(folder, "");
    bring_old_saves(folder, (root / "nowhere").u8string());
    check(!fs::exists(root / "fourth"), "nothing to copy");

    // The system's place is a file, so nothing can be written there
    write_file((root / "fifth").u8string(), bytes_of("a file"));
    folder = folder_at("fifth");
    bring_old_saves(folder, home.u8string());
    check(fs::u8path(folder.saves) == old, "the old folder is used if they cannot be copied: " + folder.saves);
}

}  // namespace

int main(int count, char** arguments) {
    const fs::path root = fs::absolute(fs::path(count > 1 ? arguments[1] : ".") / "test_system_app_folder.tmp");
    std::error_code ignored;
    fs::remove_all(root, ignored);
    fs::create_directories(root);
    check_choice(root / "choice");
    check_old_saves(root / "old");
    fs::remove_all(root, ignored);
    return result();
}
