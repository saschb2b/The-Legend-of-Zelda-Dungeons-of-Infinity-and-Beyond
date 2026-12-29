// Finds the folder of the app, and brings along what 3.0.0-beta.1 kept in places with other names.
//
//   test_system_app_folder [FOLDER]    tries it in FOLDER/test_system_app_folder.tmp
#include "system/app_folder.h"

#include <filesystem>

#include "system/platform.h"
#include "tests/archives.h"
#include "tests/system_checks.h"

using namespace beyond;
namespace fs = std::filesystem;

namespace {

void write(const fs::path& file, const std::string& contents) {
    fs::create_directories(file.parent_path());
    write_file(file.u8string(), bytes_of(contents));
}

std::string read(const fs::path& file) {
    const std::vector<uint8_t> bytes = read_file(file.u8string());
    return std::string(bytes.begin(), bytes.end());
}

void check_choice(const fs::path& root) {
    const auto choose = [](const std::string& wanted, const fs::path& program) {
        return find_chosen_folder(wanted, program.empty() ? std::string() : program.u8string() + "/");
    };
    const fs::path empty = root / "empty", with_saves = root / "saves", with_game = root / "game";
    fs::create_directories(empty);
    fs::create_directories(with_saves / "savedata");
    write(with_game / "zeldadoi.port", "x");

    check_same(choose("", empty), "", "nothing beside the program");
    check_same(choose("", {}), "", "a system that does not say where the program lies");
    check_same(choose("", with_saves), with_saves.u8string(), "saves beside it");
    check_same(choose("", with_game), with_game.u8string(), "the game beside it");
    check_same(choose((root / "mine/").u8string(), with_game), (root / "mine").u8string(), "the player's own folder comes first");
    set_environment("RECOMPLAUNCHER_DATA", (root / "launcher data").u8string());
    check_same(choose("", with_game), (root / "launcher data").u8string(), "the launcher owns the data even beside a portable game");
    check_same(choose("", {}), (root / "launcher data").u8string(), "the launcher without --data");
    check_same(choose("explicit", {}), "explicit", "an explicit --data comes first");
    set_environment("RECOMPLAUNCHER_DATA", "");
    check(!fs::exists(root / "mine"), "nothing is made by looking");
    check_same(choose("/", with_game), "/", "the top of all");
    const AppFolder folder = find_app_folder((root / "mine").u8string());
    check(folder.path == (root / "mine").u8string() && fs::u8path(folder.saves) == root / "mine/savedata" && !folder.given_by_system, "where the saves lie: " + folder.saves);
}

AppFolder folder_at(const fs::path& path, bool given_by_system) { return {path.u8string(), (path / "savedata").u8string(), given_by_system}; }

// Whether there was something to do, and where the game finds its saves then.
void check_renamed(AppFolder folder, bool renamed, const fs::path& saves, const std::string& when) {
    const std::string told = rename_places_of_beta(folder);
    check_same(told, renamed ? "What 3.0.0-beta.1 has left has got its new name" : "", when + ": what it says");
    check(fs::u8path(folder.saves) == saves, when + ": the saves are in " + folder.saves);
}

void check_pc(const fs::path& root) {
    const fs::path before = root / "beyond", now = root / "our game";
    write(before / "savedata/run/deep", "deep");
    write(before / "zeldadoi.port", "the game");
    fs::create_directories(now);  // the system makes it when it is asked for the place
    check_renamed(folder_at(now, false), false, now / "savedata", "a folder that the player has chosen");
    set_environment("RECOMPLAUNCHER", "1");
    check_renamed(folder_at(now, true), false, now / "savedata", "a launcher leaves other games alone");
    set_environment("RECOMPLAUNCHER", "");
    check_renamed(folder_at(now, true), true, now / "savedata", "a PC");
    check(read(now / "savedata/run/deep") == "deep" && read(now / "zeldadoi.port") == "the game" && !fs::exists(before), "a PC: all of it is there");
    check_renamed(folder_at(now, true), false, now / "savedata", "a PC, the next time");
    write(before / "savedata/save.ini", "older");
    check_renamed(folder_at(now, true), false, now / "savedata", "somebody has played both");
    check(read(before / "savedata/save.ini") == "older" && !fs::exists(now / "savedata/save.ini"), "somebody has played both: nothing changes");

    write(root / "other/beyond/list", "of another program");
    write(root / "other/beyond/savedata/slot1.sav", "of another program");
    check_renamed(folder_at(root / "other/our game", true), false, root / "other/our game/savedata", "another program with that name");
    check(read(root / "other/beyond/savedata/slot1.sav") == "of another program", "another program with that name: nothing changes");
}

void check_phone(const fs::path& root) {
    write(root / "Saves/NovaAdventureStep/run/deep", "deep");
    write(root / "zeldadoi.port", "the game");
    check_renamed(folder_at(root, true), true, root / "savedata", "a phone");
    check(read(root / "savedata/run/deep") == "deep" && read(root / "zeldadoi.port") == "the game", "a phone: all of it is there");
    check_renamed(folder_at(root, true), false, root / "savedata", "a phone, the next time");
}

void check_handheld(const fs::path& root) {
    const fs::path before = root / "zeldadoi-beyond", now = root / "dungeonsofinfinityandbeyond";
    write(now / "beyond.aarch64", "the new program");
    write(before / "savedata/save.ini", "older");
    check_renamed(folder_at(now, false), false, now / "savedata", "a handheld with an older version");
    write(before / "beyond.aarch64", "the program");
    write(before / "zeldadoi.port", "the game");
    check_renamed(folder_at(now, false), true, now / "savedata", "a handheld");
    check(read(now / "savedata/save.ini") == "older" && read(now / "zeldadoi.port") == "the game" && read(now / "beyond.aarch64") == "the new program",
          "a handheld: the saves and the game are there");
    write(before / "savedata/save.ini", "from the old program once more");
    check_renamed(folder_at(now, false), false, now / "savedata", "a handheld, the next time");
    check_same(read(now / "savedata/save.ini"), "older", "a handheld, the next time");
}

void check_without_permission(const fs::path& root) {
    const fs::path before = root / "beyond", now = root / "our game";
    write(before / "savedata/Users", "older");
    fs::create_directories(now);
    std::error_code problem;
    fs::permissions(root, fs::perms::owner_read | fs::perms::owner_exec, problem);
    fs::create_directory(root / "another", problem);
    if (problem) {  // whoever may do everything, and Windows, make it
        AppFolder folder = folder_at(now, true);
        const std::string told = rename_places_of_beta(folder), reason = "What 3.0.0-beta.1 has left cannot get its new name, so it is used where it is: ";
        check(told.compare(0, reason.size(), reason) == 0, "without permission: " + told);
        check(fs::u8path(folder.path) == before && fs::u8path(folder.saves) == before / "savedata", "without permission: the old folder is used, not " + folder.path);
    }
    fs::permissions(root, fs::perms::owner_all, problem);
}

}  // namespace

int main(int count, char** arguments) {
    const fs::path root = fs::absolute(fs::path(count > 1 ? arguments[1] : ".") / "test_system_app_folder.tmp");
    std::error_code ignored;
    fs::remove_all(root, ignored);
    check_choice(root / "choice");
    check_pc(root / "pc");
    check_phone(root / "phone");
    check_handheld(root / "handheld");
    check_without_permission(root / "locked");
    fs::remove_all(root, ignored);
    return result();
}
