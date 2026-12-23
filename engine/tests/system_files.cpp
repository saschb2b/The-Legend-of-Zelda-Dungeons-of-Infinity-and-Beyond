// Tries the files with real folders. All of them lie in test_system_files.tmp, which is removed before and afterwards.
//
//   test_system_files [FOLDER]        makes that in FOLDER, otherwise in the current one. Returns 1 if something is wrong
//   test_system_files full FOLDER     FOLDER lies on a small disk, which this fills. An old file has to survive that
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#if !defined(_WIN32)
#include <csignal>
#include <sys/resource.h>
#include <unistd.h>
#endif

#include "system/files.h"
#include "tests/system_checks.h"

using namespace beyond;
namespace fs = std::filesystem;

namespace {

Bytes bytes_of(const std::string& text) { return {reinterpret_cast<const uint8_t*>(text.data()), text.size()}; }

void make(const fs::path& path, const std::string& text) {
    fs::create_directories(path.parent_path());
    std::ofstream(path, std::ios::binary) << text;
}

std::string text_of(const fs::path& path) {
    std::ifstream file(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

std::string read(const Files& files, const char* name) {
    std::vector<uint8_t> contents, same;
    size_t size = 0;
    const bool there = files.read(name, contents), there_too = files.find_size(name, size);
    same.resize(size + 1);
    if (there != (there_too && files.read(name, same.data(), size)) || files.read(name, same.data(), size + 1)) return "<both ways differ>";
    same.resize(size);
    if (!there) return "<nothing>";
    return contents == same ? std::string(contents.begin(), contents.end()) : "<both ways differ>";
}

std::string list(const std::vector<std::string>& names) {
    std::string text;
    for (const std::string& name : names) text += name + " ";
    return text;
}

size_t count_files(const fs::path& folder) {
    size_t count = 0;
    for (const auto& entry : fs::recursive_directory_iterator(folder)) count += entry.is_regular_file();
    return count;
}

void check_names(const fs::path& root) {
    make(root / "game/game.droid", "the game");
    make(root / "game/Options.INI", "options of the game");
    make(root / "game/data/Data_D", "templates");
    make(root / "game/data/controller_db/SDL2.txt", "controllers");
    make(root / "game/data/controller_db/types.csv", "types");
    make(root / "game/twice", "small");
    make(root / "game/TWICE", "large");
    Files files;
    std::string error;
    check(files.open((root / "game").string() + "/", (root / "new/saves").string(), error), "open");
    check(files.ready(), "ready");
    check(fs::is_directory(root / "new/saves"), "the save folder is made");

    check(read(files, "data\\data_d") == "templates", "\\ and small letters");
    check(read(files, "DATA/Controller_DB\\sdl2.TXT") == "controllers", "any letters in folders");
    check(read(files, "./data//../options.ini") == "options of the game", ". and .. and //");
    if (text_of(root / "game/twice") == "small") {  // otherwise the system itself does not tell the two apart
        check(read(files, "twice") == "small" && read(files, "TWICE") == "large", "the exact name goes first");
        check(read(files, "Twice") == "large", "the same one in every run");
    }
    check(files.exists("GAME.DROID") && !files.exists("game") && !files.exists("data") && !files.exists(""), "exists");
    check(!files.exists("data/data_d/x") && !files.exists("nothing/here"), "exists below a file or nothing");
    check(files.folder_exists("Data\\controller_DB") && !files.folder_exists("data/data_d") && files.folder_exists(""), "folders");
    for (const char* name : {"../game/game.droid", "data/../../game/game.droid", "/../x", "C:\\x", "..\\..\\x"}) {
        check(!files.exists(name) && read(files, name) == "<nothing>", name);
        check(!files.write(name, bytes_of("x"), error) && !error.empty(), "writing out of the folder");
    }

    check(files.write("options.ini", bytes_of("saved"), error), "write");
    check(read(files, "OPTIONS.INI") == "saved" && text_of(root / "game/Options.INI") == "options of the game", "saves go first");
    check(files.write("Options.ini", bytes_of("again"), error) && read(files, "options.ini") == "again", "write in other letters");
    check(count_files(root / "new/saves") == 1, "one file in spite of other letters, and nothing left over");
    check(files.write("a\\B/c.txt", bytes_of(""), error) && read(files, "A/b/C.txt").empty(), "write makes folders");
    check(files.write("a/b/d.txt", bytes_of("d"), error) && fs::exists(root / "new/saves/a/B/d.txt"), "folders in other letters");

    check(files.copy("data/data_d", "Users_Temp", error) && read(files, "users_temp") == "templates", "copy from the game");
    check(files.write("Users", bytes_of("old"), error) && files.rename("Users_Temp", "users", error), "rename over a file");
    check(read(files, "Users") == "templates" && !files.exists("Users_Temp"), "renamed");
    check(!files.rename("Users_Temp", "Users", error) && !error.empty() && read(files, "Users") == "templates", "rename nothing");
    check(!files.rename("game.droid", "x", error) && files.exists("game.droid"), "the game's files cannot be renamed");
    check(!files.copy("nothing", "x", error) && !error.empty(), "copy nothing");
    check(files.remove("USERS", error) && !files.exists("Users"), "remove");
    check(!files.remove("Users", error) && !files.remove("game.droid", error) && files.exists("game.droid"), "remove what is not there");
    check(files.remove("options.ini", error) && read(files, "options.ini") == "options of the game", "the game's file is back");
    check(files.make_folder("x/y", error) && files.folder_exists("X\\Y"), "make a folder");

    make(root / "new/saves/data/data_x", "");
    make(root / "new/saves/data/DATA_D", "");
    check(list(files.find("data\\*", false)) == "DATA_D data_x " || list(files.find("data\\*", false)) == "Data_D data_x ", "find");
    check(list(files.find("data\\*", true)).find("controller_db ") == 0, "find with folders");
    check(list(files.find("DATA/Controller_DB/*.csv", false)) == "types.csv ", "find by the end");
    check(list(files.find("*.droid", true)) == "game.droid ", "find in the first folder");
    check(list(files.find("data/?ata_?", false)) == list(files.find("data/*", false)), "find with ?");
    check(files.find("data/controller_db/*2*2*", false).empty(), "several * that do not fit");
    check(files.find("data/controller_db/*s*2*t", false).size() == 1, "several * that fit");
    check(files.find("nothing/*", true).empty() && files.find("../*", true).empty(), "find nowhere");

    files.set_stand_in("data\\controller_db\\sdl2.txt", "none");
    check(read(files, "Data/controller_db/SDL2.txt") == "none" && files.exists("data/controller_db/sdl2.txt"), "stand-in");
    check(read(files, "data/controller_db/types.csv") == "types", "no stand-in for others");

    std::vector<uint8_t> contents;
    check(!read_file((root / "game").string(), contents), "a folder is no file");
    check(!Files().open((root / "nothing").string(), (root / "saves").string(), error) && !error.empty(), "no game folder");
    printf("      %s\n", error.c_str());
    make(root / "file", "");
    check(!Files().open((root / "game").string(), (root / "file/saves").string(), error) && !error.empty(), "no save folder");
    printf("      %s\n", error.c_str());
}

// Real files, read and written in pieces.
void check_pieces(const fs::path& root) {
    std::string all, error;
    for (uint32_t i = 0; i < 700000; i++) all += static_cast<char>(i * i >> 7);
    const std::string path = (root / "pieces").string(), fresh = path + ".new";
    make(path, "older");
    for (const size_t size : {size_t{1000}, size_t{65536}, all.size()}) {
        FileWriter writer;
        bool good = writer.open(path, error);
        for (size_t at = 0; at < all.size(); at += size) good = good && writer.write(bytes_of(all.substr(at, size)), error);
        check(good && text_of(path) != all && fs::exists(fresh), "before the end it has another name");
        check(writer.finish(error) && text_of(path) == all && !fs::exists(fresh), "a file of " + std::to_string(size) + " bytes at a time");
        make(path, "older");
    }
    {
        FileWriter writer;
        check(writer.open(path, error) && writer.write(bytes_of(all), error) && fs::exists(fresh), "write without an end");
    }
    check(text_of(path) == "older" && !fs::exists(fresh), "nothing is left of it");
    FileWriter writer;
    check(!writer.open((root / "nothing/file").string(), error) && !writer.write(bytes_of("x"), error) && !writer.finish(error), "in a folder that is not there");

    make(path, all);
    FileReader reader;
    std::string piece(5000, 0);
    uint8_t* const to = reinterpret_cast<uint8_t*>(piece.data());
    bool good = !reader.open(root.string()) && !reader.open(path + "x") && reader.open(path) && reader.size() == all.size();
    for (const size_t at : {size_t{0}, size_t{5000}, size_t{300}, all.size() - 5000}) good = good && reader.read(at, to, 5000) && piece == all.substr(at, 5000);
    check(good, "read from any place");
    check(!reader.read(all.size() - 4999, to, 5000) && !reader.read(all.size() + 1, to, 0) && reader.read(all.size(), to, 0), "not beyond the end");
    check(reader.read(7, to, 1) && piece[0] == all[7], "and go on");
}

// As in an Android app, where only the names in a list are known.
void check_listed(const fs::path& root) {
    const fs::path game = root / "assets";
    make(game / "beyond-files.txt", "game.droid\r\ndata\\Data_D\r\ndata/more/x.csv\n\n");
    make(game / "game.droid", "the game");
    make(game / "data/Data_D", "templates");
    make(game / "data/more/x.csv", "x");
    make(game / "data/hidden", "is not on the list");
    Files files;
    std::string error;
    check(files.open(game.string(), (root / "saves2").string(), error), "open a listed folder");
    check(read(files, "DATA/data_d") == "templates" && read(files, "data\\MORE\\x.csv") == "x", "read from a listed folder");
    check(!files.exists("data/hidden") && !files.exists("data") && !files.exists("nothing"), "exists in a listed folder");
    check(files.folder_exists("Data") && files.folder_exists("data/More") && !files.folder_exists("dat"), "listed folders");
    check(list(files.find("data/*", false)) == "Data_D ", "find in a listed folder");
    check(list(files.find("DATA/*", true)) == "Data_D more ", "with folders");
    check(files.write("data/new", bytes_of("new"), error) && list(files.find("data/*", false)) == "Data_D new ", "and with new ones");
}

#if !defined(_WIN32)
void check_failures(const fs::path& root) {
    make(root / "game3/game.droid", "");
    Files files;
    std::string error;
    check(files.open((root / "game3").string(), (root / "saves3").string(), error), "open");
    const std::string old(5000, 'o'), fresh(200000, 'n');
    check(files.write("Users", bytes_of(old), error), "write");

    // The file grows too large, as on a full disk.
    signal(SIGXFSZ, SIG_IGN);
    rlimit before{};
    getrlimit(RLIMIT_FSIZE, &before);
    rlimit small = before;
    small.rlim_cur = 100000;
    if (setrlimit(RLIMIT_FSIZE, &small) == 0) {
        error.clear();
        check(!files.write("Users", bytes_of(fresh), error) && !error.empty(), "writing too much fails");
        printf("      %s\n", error.c_str());
        setrlimit(RLIMIT_FSIZE, &before);
        check(read(files, "Users") == old && count_files(root / "saves3") == 1, "the old file is as it was, and nothing is left over");
    } else {
        printf("      this system has no limit for files, so too large ones were not tried\n");
    }

    if (geteuid() != 0) {
        fs::permissions(root / "saves3", fs::perms::owner_read | fs::perms::owner_exec);
        error.clear();
        check(!files.write("Users", bytes_of(fresh), error) && !error.empty(), "writing into a read-only folder fails");
        printf("      %s\n", error.c_str());
        check(!files.write("more/Users", bytes_of(fresh), error) && !files.remove("Users", error), "so do making a folder and removing");
        check(!files.rename("Users", "x", error) && !files.make_folder("y", error), "and renaming");
        fs::permissions(root / "saves3", fs::perms::owner_all);
        check(read(files, "Users") == old && count_files(root / "saves3") == 1, "the old file is as it was");
    }

    make(root / "elsewhere/real", "linked");
    fs::create_symlink(fs::absolute(root / "elsewhere/real"), root / "saves3/link");
    check(files.write("link", bytes_of("fresh"), error) && fs::is_symlink(root / "saves3/link"), "a link stays a link");
    check(text_of(root / "elsewhere/real") == "fresh", "and the file behind it is written");
}
#endif

void check_full_disk(const fs::path& root) {
    make(root / "game/game.droid", "");
    Files files;
    std::string error;
    check(files.open((root / "game").string(), (root / "saves").string(), error), "open");
    const std::string old(20000, 'o');
    check(files.write("Users", bytes_of(old), error), "write");
    std::string filler(64 * 1024, 'f');
    int count = 0;
    while (count < 10000 && files.write("filler" + std::to_string(count), bytes_of(filler), error)) count++;
    check(count > 0 && count < 10000, "the disk gets full");
    printf("      after %d files: %s\n", count, error.c_str());
    check(!files.exists("filler" + std::to_string(count)), "a half written file does not appear");
    check(!files.write("Users", bytes_of(filler), error), "writing fails");
    check(read(files, "Users") == old, "the old file is as it was");
    check(count_files(root / "saves") == static_cast<size_t>(count) + 1, "nothing is left over");
}

}  // namespace

int main(int count, char** arguments) {
    const fs::path root = fs::path(count > 1 ? arguments[count - 1] : ".") / "test_system_files.tmp";
    std::error_code ignored;
    fs::remove_all(root, ignored);
    fs::create_directories(root);
    if (count == 3 && strcmp(arguments[1], "full") == 0) {
        check_full_disk(root);
    } else {
        check_names(root);
        check_pieces(root);
        check_listed(root);
#if !defined(_WIN32)
        check_failures(root);
#endif
    }
    fs::remove_all(root, ignored);
    return result();
}
