// Tries the files with real folders. All of them lie in test_system_files.tmp, which is removed before and afterwards.
//
//   test_system_files [FOLDER]        makes that in FOLDER, otherwise in the current one. Returns 1 if something is wrong
//   test_system_files full FOLDER     FOLDER lies on a small disk, which this fills. An old file has to survive that
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#if defined(_WIN32)
#include <windows.h>
#else
#include <csignal>
#include <sys/resource.h>
#include <unistd.h>
#endif
#if !defined(__EMSCRIPTEN__)
#include <thread>
#endif

#include "system/files.h"
#include "tests/system_checks.h"

using namespace beyond;
namespace fs = std::filesystem;

namespace beyond {
#if defined(__3DS__)
struct FilesTestAccess {
    static void deny_thread(Files& files) { files.allow_async_thread_ = false; }
    static size_t cache_bytes(const Files& files) { return files.cache_bytes_; }
    static bool save_dir_known(const Files& files) { return files.save_dir_known_; }
};
#endif
}  // namespace beyond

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
    check(files.settle(error) && files.write("OPTIONS.ini", bytes_of("again and again"), error) && files.settle(error), "the same on the disk");
    check(count_files(root / "new/saves") == 1, "one file in spite of other letters, and nothing left over");
    check(files.write("a\\B/c.txt", bytes_of(""), error) && read(files, "A/b/C.txt").empty(), "write makes folders");
    check(files.write("a/b/d.txt", bytes_of("d"), error) && files.settle(error) && fs::exists(root / "new/saves/a/B/d.txt"), "folders in other letters");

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

// What the game changes is there for it at once. The disk hears of it in settle(), and of each file only once.
void check_changes(const fs::path& root) {
    const fs::path game = root / "game4", saves = root / "saves4";
    make(game / "game.droid", "the game");
    make(game / "options.ini", "of the game");
    std::string error;
    const auto on_disk = [&] {
        std::vector<std::string> all;
        for (const auto& entry : fs::recursive_directory_iterator(saves)) {
            if (entry.is_regular_file()) all.push_back(entry.path().filename().string() + "=" + text_of(entry.path()));
        }
        std::sort(all.begin(), all.end());
        return list(all);
    };
    {
        Files files;
        const auto write = [&](const char* name, const char* text) { return files.write(name, bytes_of(text), error); };
        // As the game does it
        const auto save = [&](const char* players) {
            return files.copy("Users", "Users_Temp", error) && write("USERS_TEMP", players) && files.rename("Users_Temp", "Users", error);
        };
        check(files.open(game.string(), saves.string(), error) && write("Users", "1") && write("options.ini", "a") && write("Options.ini", "b"), "change");
        check(on_disk().empty() && files.exists("users") && read(files, "users") == "1" && read(files, "options.ini") == "b", "for the game alone");
        check_same(list(files.find("*", false)), "game.droid options.ini Users ", "where it finds them, too");
        check(files.settle(error), "settle");
        check_same(on_disk(), "Users=1 options.ini=b ", "for everybody");
        check(save("2") && read(files, "Users") == "2" && !files.exists("Users_Temp") && files.find("*temp", false).empty(), "save the players");
        check_same(on_disk(), "Users=1 options.ini=b ", "still the older ones");
        check(files.settle(error), "settle");
        check_same(on_disk(), "Users=2 options.ini=b ", "and now they are safe");

        const auto before = fs::last_write_time(saves / "Users") - std::chrono::hours(1);
        fs::last_write_time(saves / "Users", before);
        check(save("2") && files.settle(error) && fs::last_write_time(saves / "Users") == before, "what is the same is not written again");

        check(files.remove("OPTIONS.INI", error) && !files.remove("options.ini", error) && read(files, "options.ini") == "of the game", "remove");
        check(list(files.find("*.ini", false)) == "options.ini " && on_disk() == "Users=2 options.ini=b ", "for the game alone");
        check(files.settle(error) && on_disk() == "Users=2 ", "for everybody");
        check(write("x", "1") && files.remove("x", error) && write("x", "12345") && files.rename("x", "X", error) && read(files, "x") == "12345", "a name in other letters");
        const Archive::Read parts = files.find_parts("x");
        check(files.settle(error) && on_disk() == "Users=2 x=12345 " && files.rename("x", "y", error) && files.settle(error), "rename");
        check_same(on_disk(), "Users=2 y=12345 ", "one file");
        uint8_t piece[3] = {};
        check(parts && parts(2, piece, 3) && piece[2] == '5' && !parts(3, piece, 3) && !parts(6, piece, 0), "a part of what was there before that");
        check(write("last", "z"), "change");
    }
    check_same(on_disk(), "Users=2 last=z y=12345 ", "whoever goes leaves nothing behind");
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

// Where a name that is taken is refused, a file takes the place of another one in two steps. The power may go before, between and after them.
void check_renames(const fs::path& root) {
    const fs::path folder = root / "steps/deep";
    const auto state = [&] {
        std::string all;
        for (const char* name : {"Users", "Users.before", "Users.new", "other"}) {
            all += fs::exists(folder / name) ? text_of((folder / name).string()) + " " : "- ";
        }
        return all;
    };
    const auto begin = [&](const char* users, const char* before, const char* fresh) {
        fs::remove_all(root / "steps");
        if (users) make(folder / "Users", users);
        if (before) make(folder / "Users.before", before);
        if (fresh) make(folder / "Users.new", fresh);
        make(folder / "other", "x");
    };
    const std::string from = (folder / "Users.new").string(), to = (folder / "Users").string();
    std::string error;
    begin("old", nullptr, "new");
    check(rename_in_steps(from, to, error) && error.empty(), "a taken name");
    check_same(state(), "new - - x ", "nothing but the new one is left");
    begin("old", "older", "new");
    check(rename_in_steps(from, to, error), "with a file in the way");
    check_same(state(), "new - - x ", "the same");
    begin(nullptr, nullptr, "new");
    check(rename_in_steps(from, to, error), "a free name");
    check_same(state(), "new - - x ", "the same");
    begin("old", nullptr, nullptr);
    check(!rename_in_steps(from, to, error) && !error.empty(), "a file that is not there");
    check_same(state(), "old - - x ", "the old one stays");

    struct Moment {
        const char *users, *before, *fresh, *state;
    };
    for (const Moment& moment : {Moment{"old", nullptr, "half", "old - half x "}, Moment{nullptr, "old", "new", "new - - x "},
                                 Moment{"new", "old", nullptr, "new - - x "}, Moment{"new", "old", "half", "new - half x "},
                                 Moment{nullptr, "old", nullptr, "old - - x "}}) {  // the last one is a file that had another name before
        begin(moment.users, moment.before, moment.fresh);
        const std::string was = state();
        end_renames((root / "steps").string(), false);
        check_same(state(), was, "only below");
        end_renames((root / "steps").string(), true);
        check_same(state(), moment.state, "after " + was);
    }
    end_renames((root / "nowhere").string(), true);
}

// The same for the players on a card where the system does it, and not this program.
void check_power(const fs::path& root) {
    make(root / "game7/game.droid", "");
    const fs::path saves = root / "saves7";
    make(saves / "Users.new", "all of them");
    std::string error;
    for (const char* fresh : {"", "half"}) {
        Files files;
        check(files.open((root / "game7").string(), saves.string(), error) && error.empty(), "open");
        check_same(read(files, "Users"), "all of them", "the players of the last save");
        if (*fresh) check_same(text_of(saves / "Users.new"), "half", "what was not finished takes no place");
        make(saves / "Users.new", "half");
    }
}

void check_files_in(const fs::path& root) {
    const fs::path texts = root / "texts";
    for (const char* name : {"it.po", "fr.po", "fr.po.old", ".po", "notes.txt", "below/es.po"}) make(texts / name, "a file");
    fs::create_directories(texts / "folder.po");
    check(list(files_in(texts.u8string(), ".po")) == "fr.po it.po ", "the files with one ending");
    check(files_in((root / "nowhere").u8string(), ".po").empty() && files_in("", ".po").empty(), "no folder");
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
// What the disk does not take stays there as it was. The game goes on with its own, and brings that as soon as it can.
void check_failures(const fs::path& root) {
    make(root / "game3/game.droid", "");
    Files files;
    std::string error;
    const fs::path saves = root / "saves3";
    check(files.open((root / "game3").string(), saves.string(), error), "open");
    const std::string old(5000, 'o'), fresh(200000, 'n');
    check(files.write("Users", bytes_of(old), error) && files.settle(error) && files.trouble() == Files::Trouble::kNone, "write");
    const auto check_refused = [&](const std::string& what) {
        error.clear();
        check(!files.settle(error) && !error.empty(), what + " fails");
        printf("      %s\n", error.c_str());
        check(text_of(saves / "Users") == old && count_files(saves) == 1, what + ": the old file is as it was, and nothing is left over");
        check(files.settle(error), what + ": nobody tries it all the time");
    };

    // The file grows too large, as on a full disk.
    signal(SIGXFSZ, SIG_IGN);
    rlimit before{};
    getrlimit(RLIMIT_FSIZE, &before);
    rlimit small = before;
    small.rlim_cur = 100000;
    if (setrlimit(RLIMIT_FSIZE, &small) == 0) {
        check(files.write("Users", bytes_of(fresh), error) && read(files, "Users") == fresh, "write too much");
        check_refused("writing too much");
        check(read(files, "Users") == fresh && files.trouble() == Files::Trouble::kRefused, "the game goes on with its own, and hears of it");
        setrlimit(RLIMIT_FSIZE, &before);
        files.try_again();
        check(files.settle(error) && text_of(saves / "Users") == fresh && files.trouble() == Files::Trouble::kNone, "until it works");
        check(files.write("Users", bytes_of(old), error) && files.settle(error) && count_files(saves) == 1, "write");
    } else {
        printf("      this system has no limit for files, so too large ones were not tried\n");
    }

    if (geteuid() != 0) {
        fs::permissions(saves, fs::perms::owner_read | fs::perms::owner_exec);
        check(files.write("Users", bytes_of(fresh), error), "write into a read-only folder");
        check_refused("writing into a read-only folder");
        check(!files.write("more/Users", bytes_of(fresh), error) && !files.make_folder("y", error), "so does making a folder");
        check(files.rename("Users", "Users_Old", error), "rename there");
        check_refused("renaming there");
        check(files.trouble() == Files::Trouble::kRefused, "the game hears of it");
        check(files.remove("Users_Old", error) && !files.exists("Users_Old") && !files.exists("Users"), "remove there");
        check_refused("removing there");
        check(files.trouble() == Files::Trouble::kNone, "nobody misses players because of a file too many");
        check(files.write("Users", bytes_of(fresh), error) && files.write("x", bytes_of("x"), error), "write there");
        check_refused("writing two files there");
        fs::permissions(saves, fs::perms::owner_all);
        check(files.remove("x", error) && files.settle(error) && files.trouble() == Files::Trouble::kNone, "the next change brings all of it");
        check(text_of(saves / "Users") == fresh && count_files(saves) == 1, "and nothing else");
    }

    make(root / "elsewhere/real", "linked");
    fs::create_symlink(fs::absolute(root / "elsewhere/real"), root / "saves3/link");
    check(files.write("link", bytes_of("fresh"), error) && files.settle(error) && fs::is_symlink(root / "saves3/link"), "a link stays a link");
    check(text_of(root / "elsewhere/real") == "fresh", "and the file behind it is written");
}
#endif

// As long as this is there nobody can read the file, as if another program had it.
class Held {
public:
#if defined(_WIN32)
    explicit Held(const fs::path& path) : file_(CreateFileW(path.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr)) {}
    ~Held() { CloseHandle(file_); }
    static bool can() { return true; }

private:
    const HANDLE file_;
#else
    explicit Held(const fs::path& path) : path_(path) { fs::permissions(path_, fs::perms::none); }
    ~Held() {
        std::error_code unknown;  // it may have another name by now
        fs::permissions(path_, fs::perms::owner_read | fs::perms::owner_write, unknown);
    }
    static bool can() { return geteuid() != 0; }

private:
    const fs::path path_;
#endif
public:
    Held(const Held&) = delete;
    Held& operator=(const Held&) = delete;
};

// "Game saved" is only true if it is, and no players are lost because their file has gone or nobody can read it for a moment.
void check_players(const fs::path& root) {
    make(root / "game6/game.droid", "");
    const fs::path saves = root / "saves6";
    std::string error;
    const auto open = [&](Files& files) { check(files.open((root / "game6").string(), saves.string(), error), "open " + error); };
    // As the game does it (User_Save). Whether it is told that all is well
    const auto save = [&](Files& files, const char* players) {
        if (files.exists("Users") && files.copy("Users", "Users_Temp", error) && files.write("Users_Temp", bytes_of(players), error)) files.rename("Users_Temp", "Users", error);
        files.settle(error);
        return files.trouble() == Files::Trouble::kNone;
    };
    const auto are_saved = [&](Files& files, const char* players, const std::string& what) {
        check(save(files, players), what + ": saved");
        check_same(text_of(saves / "Users"), players, what + ": what is on the disk");
    };
    make(saves / "Users", "0");
    {
        Files files;
        open(files);
        check_same(read(files, "Users"), "0", "the players");
        fs::remove(saves / "Users");
        are_saved(files, "1", "the file goes after it was read");
        fs::remove(saves / "Users");
        are_saved(files, "2", "after it was written");
        fs::remove_all(saves);
        are_saved(files, "3", "with its folder");
        fs::remove_all(saves);
        make(saves, "no folder");
        check(!save(files, "4") && files.trouble() == Files::Trouble::kRefused, "where there can be no folder the game hears that it is not saved");
        fs::remove(saves);
        files.try_again();
        check(files.settle(error) && files.trouble() == Files::Trouble::kNone && text_of(saves / "Users") == "4", "and later it is");
        make(saves / "Users", "of another device");
        check_same(read(files, "Users"), "of another device", "whoever puts another file there plays with that one");
        check(files.remove("Users", error) && !files.exists("Users") && files.settle(error) && !files.exists("Users") && !fs::exists(saves / "Users"), "what the game removes is gone");
    }
    if (!Held::can()) return;
    make(saves / "Users", "good");
    make(saves / "options.ini", "all options");
    {
        Files files;
        open(files);
        std::vector<uint8_t> contents;
        {
            const Held players(saves / "Users"), options(saves / "options.ini");
            check(!files.read("Users", contents) && files.exists("Users") && !files.read("options.ini", contents), "another program has the files");
        }
        // The game takes them for broken and begins with new ones, and only then they can be read again.
        check(files.write("Users", bytes_of("new"), error) && !files.write("options.ini", bytes_of("one option"), error) && files.settle(error), "the game writes both");
        check(text_of(saves / "Users") == "new" && text_of(saves / "Users_Unreadable") == "good", "the players of before are still there");
        check(text_of(saves / "options.ini") == "all options", "and so are the options");
        check(read(files, "options.ini") == "all options" && files.write("options.ini", bytes_of("more options"), error) && files.settle(error), "after that it is as always");
        check_same(text_of(saves / "options.ini"), "more options", "the options");
        {
            const Held players(saves / "Users");
            save(files, "newer");
        }
        files.try_again();
        check(files.settle(error) && text_of(saves / "Users") == "newer" && !fs::exists(saves / "Users_Unreadable_2"), "what the game knows needs no other name");
    }
#if defined(_WIN32)
    // Whoever looks for viruses opens a file as soon as it is written, and as long as it is open it gets no other name.
    {
        Files files;
        open(files);
        make(saves / "Users.new", "");
        const HANDLE looked = CreateFileW((saves / "Users.new").c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
        std::thread other([looked] {
            Sleep(100);
            CloseHandle(looked);
        });
        are_saved(files, "looked at", "a new file that is held for a moment");
        other.join();
        check_same(last_name(fs::path(L"a/half \xd83d.txt")), "half \xef\xbf\xbd.txt", "a name that is no text");
    }
#endif
#if !defined(__EMSCRIPTEN__)
    make(saves / "Users", "good");
    Files files;
    open(files);
    for (const bool writes : {false, true}) {
        auto held = std::make_unique<Held>(saves / "Users");
        std::thread other([&held] {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            held.reset();
        });
        if (writes) are_saved(files, "better", "a file that is held for a moment");
        else check_same(read(files, "Users"), "good", "a file that is held for a moment");
        other.join();
    }
#endif
}

void check_full_disk(const fs::path& root) {
    make(root / "game/game.droid", "");
    Files files;
    std::string error;
    check(files.open((root / "game").string(), (root / "saves").string(), error), "open");
    const std::string old(20000, 'o');
    check(files.write("Users", bytes_of(old), error) && files.settle(error), "write");
    std::string filler(64 * 1024, 'f');
    int count = 0;
    while (count < 10000 && files.write("filler" + std::to_string(count), bytes_of(filler), error) && files.settle(error)) count++;
    check(count > 2 && count < 10000, "the disk gets full");
    printf("      after %d files: %s\n", count, error.c_str());
    check(!fs::exists(root / ("saves/filler" + std::to_string(count))), "a half written file does not appear");
    check(files.trouble() == Files::Trouble::kNone, "the players are all right");
    check(files.write("Users", bytes_of(filler), error) && !files.settle(error), "writing fails");
    check(text_of(root / "saves/Users") == old && read(files, "Users") == filler, "the old file is as it was, and the game has its new one");
    check(files.trouble() == Files::Trouble::kFull, "it hears why");
    check(count_files(root / "saves") == static_cast<size_t>(count) + 1, "nothing is left over");
    for (const char* name : {"filler0", "filler1", "filler2"}) fs::remove(root / "saves" / name);
    files.try_again();
    check(files.settle(error) && files.trouble() == Files::Trouble::kNone && text_of(root / "saves/Users") == filler, "with some room it works");
}

// For what must leave no trace
void check_seal(const fs::path& root) {
    Files files;
    std::string error;
    make(root / "sealed/kept.txt", "as before");
    check(files.open((root / "game").string(), (root / "sealed").string(), error), "open " + error);
    files.seal(true);
    check(files.write("kept.txt", bytes_of("another"), error) && files.write("new.txt", bytes_of("new"), error), "whoever writes hears that all is well");
    check(files.rename("kept.txt", "moved.txt", error) && files.remove("kept.txt", error) && files.make_folder("folder", error), "also who does something else");
    check(read(files, "kept.txt") == "as before" && count_files(root / "sealed") == 1 && !fs::exists(root / "sealed/folder"), "but nothing changes");
    files.set_guest(true);
    files.seal(false);
    check(files.write("kept.txt", bytes_of("another"), error) && files.copy("kept.txt", "copy", error) &&
              files.rename("kept.txt", "other", error) && files.remove("kept.txt", error) && files.make_folder("folder", error), "a guest can do the same");
    check(files.settle(error) && read(files, "kept.txt") == "as before" && count_files(root / "sealed") == 1 && !fs::exists(root / "sealed/folder"),
          "the end of the benchmark cannot let the guest write");
    files.set_guest(false);
    check(files.write("kept.txt", bytes_of("another"), error) && read(files, "kept.txt") == "another", "until it is open again");
}

// Deferred quiet settings writes (3DS) must preserve Files::settle failure, retry, durable rename ordering, bounds and clean shutdown.
void check_quiet_settle(const fs::path& root) {
    const fs::path game = root / "game8", saves = root / "saves8";
    make(game / "game.droid", "");
    std::string error;

    // Rapid repeated writes across case variants and clean shutdown without an explicit settle().
    {
        Files files;
        check(files.open(game.string(), saves.string(), error), "quiet: open");
        for (int i = 0; i < 40; ++i) {
            const char* opt = (i % 2 == 0) ? "options.ini" : "OPTIONS.INI";
            const char* menu = (i % 2 == 0) ? "nova-menu.ini" : "NOVA-MENU.INI";
            const std::string opt_val = "opt=" + std::to_string(i);
            const std::string menu_val = "menu=" + std::to_string(i);
            check(files.write(opt, bytes_of(opt_val), error) && files.write(menu, bytes_of(menu_val), error), "quiet: rapid write");
            check(files.settle_quiet(error), "quiet: rapid settle_quiet");
            check(read(files, "options.ini") == opt_val && read(files, "nova-menu.ini") == menu_val, "quiet: game sees latest");
        }
        check(files.exists("options.ini") && files.exists("nova-menu.ini"), "quiet: exists while queued");
        check_same(list(files.find("*.ini", false)), "nova-menu.ini options.ini ", "quiet: find while queued");
    }
    check_same(text_of(saves / "options.ini"), "opt=39", "quiet: shutdown flushes options.ini");
    check_same(text_of(saves / "nova-menu.ini"), "menu=39", "quiet: shutdown flushes nova-menu.ini");
    check(count_files(saves) == 2, "quiet: no leftover temp or duplicate case files");

    // Mixed batches, deletes, renames, player files and non-settings files stay on the synchronous durable path.
    {
        Files files;
        check(files.open(game.string(), saves.string(), error), "quiet: reopen");
        check(files.write("Users", bytes_of("p1"), error) && files.write("options.ini", bytes_of("o1"), error) && files.settle_quiet(error), "quiet: mixed batch");
        check(text_of(saves / "Users") == "p1" && text_of(saves / "options.ini") == "o1", "quiet: mixed batch is immediately durable");
        check(files.write("other.txt", bytes_of("x"), error) && files.settle_quiet(error), "quiet: non-settings write");
        check_same(text_of(saves / "other.txt"), "x", "quiet: non-settings is immediately durable");
        check(files.write("sub/options.ini", bytes_of("sub"), error) && files.settle_quiet(error), "quiet: subfolder write");
        check_same(text_of(saves / "sub/options.ini"), "sub", "quiet: subfolder is immediately durable");
        check(files.write("options.ini", bytes_of("to_delete"), error) && files.settle_quiet(error), "quiet: queue before delete");
        check(files.remove("options.ini", error) && files.settle_quiet(error), "quiet: delete drains synchronously");
        check(!fs::exists(saves / "options.ini") && !files.exists("options.ini"), "quiet: deleted on disk immediately");

        // Durable rename ordering: old file stays on disk if new target fails to write, then completes on retry.
        check(files.write("options.ini", bytes_of("keep_me"), error) && files.settle_quiet(error), "quiet: queue before rename");
        fs::create_directory(saves / "options.bak.new");
        check(files.rename("options.ini", "options.bak", error), "quiet: rename queued");
        error.clear();
        check(!files.settle_quiet(error) && !error.empty(), "quiet: blocked rename fails");
        check(fs::exists(saves / "options.ini") && text_of(saves / "options.ini") == "keep_me" && !fs::exists(saves / "options.bak"),
              "quiet: old file survives failed rename");
        fs::remove(saves / "options.bak.new");
        files.try_again();
        check(files.settle_quiet(error), "quiet: rename succeeds on retry");
        check(!fs::exists(saves / "options.ini") && text_of(saves / "options.bak") == "keep_me", "quiet: rename completed cleanly");
    }

#if !defined(_WIN32)
    // Failure, non-suppression of retries by cache, and recovery after read-only failure.
    if (geteuid() != 0) {
        const fs::path saves_fail = root / "saves8_fail";
        Files files;
        check(files.open(game.string(), saves_fail.string(), error), "quiet fail: open");
        check(files.write("nova-menu.ini", bytes_of("v1"), error) && files.settle(error), "quiet fail: seed v1");
        fs::permissions(saves_fail, fs::perms::owner_read | fs::perms::owner_exec);
        check(files.write("nova-menu.ini", bytes_of("v2"), error), "quiet fail: write v2");
        error.clear();
        const bool quiet_ok = files.settle_quiet(error);
        const bool drain_ok = files.settle(error);
        check((!quiet_ok || !drain_ok) && !error.empty(), "quiet fail: reports write error on drain");
        check_same(text_of(saves_fail / "nova-menu.ini"), "v1", "quiet fail: disk keeps v1");
        check_same(read(files, "nova-menu.ini"), "v2", "quiet fail: game still reads v2");
        check(files.settle(error), "quiet fail: nobody retries without try_again or new change");
        fs::permissions(saves_fail, fs::perms::owner_all);
        files.try_again();
        check(files.settle(error) && text_of(saves_fail / "nova-menu.ini") == "v2", "quiet fail: retry writes v2 (cache did not suppress)");

        // Same retry check when writing identical bytes via settle_quiet after an async failure.
        fs::permissions(saves_fail, fs::perms::owner_read | fs::perms::owner_exec);
        check(files.write("nova-menu.ini", bytes_of("v3"), error), "quiet fail: write v3");
        error.clear();
        const bool q2 = files.settle_quiet(error);
        const bool d2 = files.settle(error);
        check((!q2 || !d2) && !error.empty(), "quiet fail: v3 fails");
        check_same(text_of(saves_fail / "nova-menu.ini"), "v2", "quiet fail: disk keeps v2");
        fs::permissions(saves_fail, fs::perms::owner_all);
        check(files.write("nova-menu.ini", bytes_of("v3"), error) && files.settle_quiet(error) && files.settle(error), "quiet fail: rewrite v3 succeeds");
        check_same(text_of(saves_fail / "nova-menu.ini"), "v3", "quiet fail: disk now has v3");
    }
#endif

#if defined(__3DS__)
    // Thread-creation failure falls back to the synchronous durable path cleanly.
    {
        const fs::path saves_fb = root / "saves8_fb";
        Files files;
        check(files.open(game.string(), saves_fb.string(), error), "quiet fb: open");
        FilesTestAccess::deny_thread(files);
        check(files.write("options.ini", bytes_of("sync_fb"), error) && files.settle_quiet(error), "quiet fb: write succeeds synchronously");
        check_same(text_of(saves_fb / "options.ini"), "sync_fb", "quiet fb: immediately on disk");
#if !defined(_WIN32)
        if (geteuid() != 0) {
            fs::permissions(saves_fb, fs::perms::owner_read | fs::perms::owner_exec);
            error.clear();
            check(files.write("options.ini", bytes_of("blocked"), error) && !files.settle_quiet(error) && !error.empty(), "quiet fb: fails synchronously");
            check(text_of(saves_fb / "options.ini") == "sync_fb" && read(files, "options.ini") == "blocked", "quiet fb: preserves old disk and new memory");
            fs::permissions(saves_fb, fs::perms::owner_all);
            files.try_again();
            check(files.settle_quiet(error) && text_of(saves_fb / "options.ini") == "blocked", "quiet fb: recovers on retry");
        }
#endif
    }

    // Cache byte bound and directory-entry count bound.
    {
        const fs::path saves_bound = root / "saves8_bound";
        Files files;
        check(files.open(game.string(), saves_bound.string(), error), "quiet bound: open");
        for (int i = 0; i < 6; ++i) {
            const std::string name = "blob_" + std::to_string(i);
            const std::string payload(60 * 1024, static_cast<char>('a' + i));
            check(files.write(name, bytes_of(payload), error) && files.settle(error), "quiet bound: write blob");
            check(FilesTestAccess::cache_bytes(files) <= 256 * 1024, "quiet bound: cache bytes stay within limit");
        }
        for (int i = 0; i < 6; ++i) {
            const std::string name = "blob_" + std::to_string(i);
            const std::string expected(60 * 1024, static_cast<char>('a' + i));
            check(read(files, name.c_str()) == expected, "quiet bound: evicted blob still reads identically");
            check(FilesTestAccess::cache_bytes(files) <= 256 * 1024, "quiet bound: cache bytes bounded after read");
        }

        const fs::path saves_many = root / "saves8_many";
        for (int i = 0; i < 260; ++i) make(saves_many / ("f_" + std::to_string(i)), std::to_string(i));
        Files many;
        check(many.open(game.string(), saves_many.string(), error), "quiet bound: open many");
        check(!FilesTestAccess::save_dir_known(many), "quiet bound: oversized folder disables directory cache");
        check_same(read(many, "f_259"), "259", "quiet bound: reads still work without directory cache");
        check(many.write("options.ini", bytes_of("many_ok"), error) && many.settle_quiet(error) && text_of(saves_many / "options.ini") == "many_ok",
              "quiet bound: settle_quiet falls back synchronously when directory cache is disabled");
    }
#endif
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
        check_changes(root);
        check_pieces(root);
        check_renames(root);
        check_power(root);
        check_files_in(root);
        check_listed(root);
        check_seal(root);
        check_players(root);
        check_quiet_settle(root);
#if !defined(_WIN32)
        check_failures(root);
#endif
    }
    fs::remove_all(root, ignored);
    return result();
}
