// Reads the game's files out of the package zeldadoi.port.
//
//   test_system_package [FOLDER]           with small packages that it makes itself, in FOLDER/test_system_package.tmp
//   test_system_package all GAME UNPACKED  GAME holds the real package, UNPACKED is a folder with what `unzip` makes of it. Every
//                                          file and every search has to give the same from both
#include <algorithm>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <set>

#include "core/png.h"
#include "system/files.h"
#include "tests/archives.h"
#include "tests/system_checks.h"

using namespace beyond;
namespace fs = std::filesystem;

namespace {

// The contents of a file. All ways to read it have to agree.
std::string text(const Files& files, const std::string& name) {
    std::vector<uint8_t> contents, same;
    size_t size = 0;
    const bool there = files.read(name, contents), there_too = files.find_size(name, size);
    same.resize(size + 1);
    if (there != (there_too && files.read(name, same.data(), size)) || files.read(name, same.data(), size + 1)) return "<two ways differ>";
    same.resize(size);
    if (!there) return "<nothing>";
    if (const Archive::Read read = files.find_parts(name)) {
        std::vector<uint8_t> parts(size);
        for (size_t at = 0; at < size; at += 2) {
            if (!read(at, parts.data() + at, std::min<size_t>(2, size - at))) return "<a part is missing>";
        }
        if (parts != contents) return "<the parts differ>";
    }
    return contents == same ? std::string(contents.begin(), contents.end()) : "<two ways differ>";
}

std::string list(const std::vector<std::string>& names) {
    std::string all;
    for (const std::string& name : names) all += name + " ";
    return all;
}

void make(const fs::path& path, const std::vector<uint8_t>& contents) {
    fs::create_directories(path.parent_path());
    write_file(path.u8string(), contents);
}

std::vector<ArchivedFile> package_files() {
    return {{"assets/", {}}, {"assets/game.droid", bytes_of("the game")}, {"assets/options.ini", bytes_of("of the package")}, {"assets/data/", {}},
            {"assets/data/Data_D", bytes_of("templates")}, {"assets/data/characters/", {}}, {"assets/data/characters/3/", {}},
            {"assets/data/characters/3/B b [1].png", bytes_of("b")}, {"assets/data/characters/3/a.png", bytes_of("a")},
            {"assets/data/characters/3/names.txt", {}}, {"assets/data/nothing/", {}}, {"lib/arm64-v8a/player.so", bytes_of("another program")}};
}

// The compiled game still sees the player's own pictures, but no general search of the download is turned back on.
void check_custom(const fs::path& root) {
    const fs::path data = root / "player", saves = data / "savedata", custom = data / "Custom";
    Files files;
    std::string error;
    check(files.open((root / "game").u8string(), saves.u8string(), error), "open for custom files");
    files.only_sound_groups();
    if (!files.custom_mode()) {
        check(files.list_custom("Characters").empty() && !fs::exists(custom), "no custom folders on this platform");
        return;
    }
    check(files.list_custom("Music/Last Boss").empty() && fs::is_directory(custom / "Music/Last Boss"), "a place with spaces");
    check(files.list_custom("Characters/Monkey").empty() && fs::is_directory(custom / "Characters/Monkey"), "a slot by name");
    check(files.list_custom("Characters/Monkey/Pal").empty() && !fs::exists(custom / "Characters/Monkey/Pal"), "no empty palettes");
    check(files.list_custom("Characters/3").empty() && !fs::exists(custom / "Characters/3"), "no empty numbered slots");
    check(!fs::exists(root / "game/Custom") && !fs::exists(saves / "Custom"), "only beside the chosen saves");
    const fs::path music = custom / "Music/Last Boss";
    make(music / "B.OGG", bytes_of("two"));
    make(music / "a.ogg", bytes_of("one"));
    make(music / "notes.txt", bytes_of("no"));
    check(list(files.list_custom("Music/Last Boss")) == "a.ogg B.OGG ", "sorted bare names of tracks only");
    std::vector<uint8_t> bytes;
    check(files.read_custom("Music/Last Boss/a.ogg", bytes, 3) && bytes == bytes_of("one"), "the caller sets the limit");
    check(!files.read_custom("Music/Last Boss/a.ogg", bytes, 2) && bytes.empty(), "no partial or stale bytes");
    check(files.read_custom_prefix("Music/Last Boss/a.ogg", bytes, 2) && bytes == bytes_of("on"), "only the first bytes of a track");
    check(files.read_custom_prefix("Music/Last Boss/a.ogg", bytes, 9) && bytes == bytes_of("one"), "a short file has no extra bytes");
    make(music / "a.ogg", bytes_of("new"));
    check(files.read_custom("Music/Last Boss/a.ogg", bytes, 3) && bytes == bytes_of("new"), "the next read sees a replacement");
    for (const char* path : {"../Music", "/Music", "Music//Last Boss", "Music/../escape", "Music/C:", "Music/One/Two", "Characters/\\other", "Other/Foo"}) {
        check(files.list_custom(path).empty() && !files.read_custom(std::string(path) + "/a.ogg", bytes, 3), "refuse an unsafe folder");
    }
    check(!files.read_custom("Music/Last Boss/notes.txt", bytes, 99) && !fs::exists(custom / "escape"), "only supported files");
    const auto sheet = write_png(Pixels{128, 448, std::vector<uint8_t>(128 * 448 * 4, 150)});
    const auto palette = write_png(Pixels{4, 15, std::vector<uint8_t>(4 * 15 * 4, 200)});
    make(data / "data/characters/3/old.png", sheet);
    make(saves / "data/Characters/3/pAL/blue.png", palette);
    make(custom / "Characters/3/new.PNG", sheet);
    make(custom / "Characters/3/broken.png", bytes_of("bad"));
    make(custom / "Characters/3/Pal/wrong.png", sheet);
    check(list(files.list_custom("Characters/3")) == "broken.png new.PNG old.png ", "custom pictures first, then the numbered folder");
    Pixels picture;
    check(files.read_custom_sheet("Characters/3/old.png", picture) && picture.width == 128 && picture.height == 448, "numbered picture under data");
    check(list(files.list_custom("Characters/3/Pal")) == "wrong.png blue.png ", "any name of a legacy palette, even with other case in the folder");
    check(files.read_custom_sheet("Characters/3/Pal/blue.png", picture) && picture.width == 4 && picture.height == 15, "numbered palette under saves");
    check(!files.read_custom_sheet("Characters/3/Pal/wrong.png", picture) && !files.read_custom_sheet("Characters/3/broken.png", picture), "wrong size or damaged");
    make(custom / "Characters/Juniper.png", sheet);
    make(custom / "Characters/Pal/Juniper.png", palette);
    check(list(files.list_custom("Characters/Pal")) == "Juniper.png " && files.read_custom_sheet("Characters/Juniper.png", picture) &&
          files.read_custom_sheet("Characters/Pal/Juniper.png", picture) && picture.width == 4, "a picture and its palette beside the slot folders");
    make(custom / "Characters/invisible.png", write_png(Pixels{128, 448, std::vector<uint8_t>(128 * 448 * 4)}));
    check(!files.read_custom_sheet("Characters/invisible.png", picture), "nothing visible on the sheet");
    check(!files.exists("data/characters/3/old.png") && !files.exists("Custom/Characters/3/new.PNG"), "the usual search is unchanged");
    make(custom / "Characters/3/old.png", palette);
    check(!files.read_custom_sheet("Characters/3/old.png", picture), "a custom file shadows the older file but a palette is not a sheet");
    std::error_code problem;
    fs::resize_file(music / "a.ogg", 16 * 1024 * 1024 + 1, problem);
    if (!problem) check(!files.read_custom_prefix("Music/Last Boss/a.ogg", bytes, 2) && bytes.empty(), "no prefix from an oversized track");
    std::vector<uint8_t> padded = sheet;
    padded.resize(1024 * 1024 + 1);
    make(custom / "Characters/too-big.png", padded);
    check(!files.read_custom_sheet("Characters/too-big.png", picture), "size checked before decoding");
    fs::create_directory_symlink(fs::absolute(music), custom / "Music/Link", problem);
    if (!problem) check(files.list_custom("Music/Link").empty() && !files.read_custom("Music/Link/a.ogg", bytes, 3), "no linked folders");
    fs::create_symlink(fs::absolute(music / "B.OGG"), music / "link.ogg", problem);
    if (!problem) check(!files.read_custom("Music/Last Boss/link.ogg", bytes, 3) && files.list_custom("Music/Last Boss").size() == 2, "no linked files");
    const fs::path outside = root / "outside";
    make(outside / "Music/Castle/other.ogg", bytes_of("outside"));
    fs::rename(custom, data / "kept");
    fs::create_directory_symlink(fs::absolute(outside), custom, problem);
    if (!problem) {
        check(files.list_custom("Music/New").empty() && !fs::exists(outside / "Music/New"), "a linked Custom never receives a new folder");
        check(!files.read_custom_prefix("Music/Castle/other.ogg", bytes, 2), "a linked Custom never supplies a file");
    }
}

void check_places(const fs::path& root) {
    make(root / "game/zeldadoi.port", make_archive(package_files()));
    make(root / "game/data/characters/3/c.png", bytes_of("beside the package"));
    make(root / "game/data/characters/3/A.PNG", bytes_of("instead of the one in it"));
    Files files;
    std::string error;
    check(files.open((root / "game").u8string(), (root / "saves").u8string(), error), "open: " + error);
    check(text(files, "game.droid") == "the game" && text(files, "DATA\\data_d") == "templates", "read from the package");
    check(text(files, "data/characters/3/b B [1].PNG") == "b", "a name with spaces");
    check(files.exists("data/characters/3/names.txt") && text(files, "data/characters/3/names.txt").empty(), "an empty file");
    check(text(files, "data/characters/3/a.png") == "instead of the one in it", "files in the folder go first");
    check(files.write("Data/Characters/3/a.png", view(bytes_of("saved")), error) && text(files, "data/characters/3/a.png") == "saved", "and saves before them");
    check(files.write("OPTIONS.INI", view(bytes_of("of the player")), error) && text(files, "options.ini") == "of the player", "saves go before the package");
    check(files.remove("options.ini", error) && text(files, "options.ini") == "of the package", "which stays as it is");
    check(!files.remove("game.droid", error) && files.exists("game.droid"), "nobody can remove what lies in it");
    check(files.copy("data/data_d", "copy", error) && text(files, "copy") == "templates", "copy out of it");

    check(!files.exists("data") && !files.exists("data/") && !files.exists("assets/game.droid") && !files.exists("lib/arm64-v8a/player.so") &&
          !files.exists("../lib/arm64-v8a/player.so") && !files.exists(""), "what is no file of the game");
    check(files.folder_exists("data/characters\\3") && files.folder_exists("DATA/Characters") && files.folder_exists("data/nothing/") &&
          files.folder_exists(""), "folders");
    check(!files.folder_exists("data/data_d") && !files.folder_exists("dat") && !files.folder_exists("lib"), "what is no folder");
    check(list(files.find("data/characters/3/*.png", false)) == "A.PNG B b [1].png c.png ", "find in all three places: " + list(files.find("data/characters/3/*.png", false)));
    check(list(files.find("DATA\\*", true)) == "Characters Data_D nothing " && list(files.find("data\\*", false)) == "Data_D ", "find folders");
    check(files.find_parts("data/data_d") && files.find_parts("copy") && !files.find_parts("data") && !files.find_parts("nothing"), "what can be read in parts");
    check(list(files.find("*.droid", true)) == "game.droid " && files.find("nothing/*", true).empty() && files.find("data/nothing/*", true).empty(), "find at the top and nowhere");
}

// The files that our additions bring lie in their pack. It is in memory.
void check_added(const fs::path& root) {
    make(root / "mixed/zeldadoi.port", make_archive(package_files()));
    make(root / "mixed/buttons/b.png", bytes_of("beside the pack"));
    make(root / "mixed/buttons/c.png", bytes_of("only in the folder"));
    const std::vector<uint8_t> pack = make_archive({{"additions.txt", bytes_of("the list")}, {"buttons/a.png", bytes_of("a button"), true},
        {"buttons/b.png", bytes_of("another button")}, {"data/data_d", bytes_of("ours")}, {"pictures/x.png", bytes_of("a sprite")}});
    Files files;
    std::string error;
    check(files.open((root / "mixed").u8string(), (root / "saves3").u8string(), error) && !files.exists("buttons/a.png"), "a folder without the pack");
    check(files.set_added(view(pack), {"buttons/a.png", "buttons/b.png", "data/data_d"}, error), "set_added: " + error);
    check(text(files, "Buttons\\A.png") == "a button" && text(files, "buttons/b.png") == "another button", "the pack goes before the folder");
    check(text(files, "buttons/c.png") == "only in the folder" && text(files, "Data/Data_D") == "ours", "and before the package");
    check(files.find_parts("buttons/b.png") && !files.find_parts("buttons/a.png"), "in parts only what does not have to be unpacked");
    check(!files.exists("additions.txt") && !files.exists("pictures/x.png"), "what the game reads out of the pack itself is no file");
    check(list(files.find("buttons/*.png", false)) == "a.png b.png c.png " && list(files.find("*", true)) == "buttons data game.droid options.ini zeldadoi.port ",
          "find in all places: " + list(files.find("*", true)));
    check(files.folder_exists("BUTTONS") && !files.folder_exists("pictures"), "folders in the pack");
    check(files.write("buttons/a.png", view(bytes_of("saved")), error) && text(files, "buttons/a.png") == "saved", "saves go before the pack");
    check(files.copy("buttons/b.png", "copy", error) && text(files, "copy") == "another button", "copy out of the pack");
    check(!files.set_added(view(pack), {"buttons/x.png"}, error) && error.find("buttons/x.png") != error.npos, "a name that is not in the pack");
    check(files.set_added({}, {}, error) && text(files, "buttons/b.png") == "beside the pack" && text(files, "data/data_d") == "templates", "and without the pack again");
}

void check_damaged(const fs::path& root) {
    std::string error;
    std::vector<ArchivedFile> wrong = package_files();
    wrong[4].checksum = 1;
    const std::vector<uint8_t> bytes = make_archive(wrong);
    make(root / "damaged/zeldadoi.port", bytes);
    {
        Files files;
        check(files.open((root / "damaged").u8string(), (root / "saves2").u8string(), error), "open with a damaged file in it");
        check(files.exists("data/data_d") && text(files, "data/data_d") == "<nothing>" && text(files, "game.droid") == "the game", "only that file cannot be read");
    }
    for (const size_t size : {size_t{0}, size_t{10}, bytes.size() / 2, bytes.size() - 1}) {
        make(root / "damaged/zeldadoi.port", {bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(size)});
        error.clear();
        check(!Files().open((root / "damaged").u8string(), (root / "saves2").u8string(), error) && error.find("zeldadoi.port") != error.npos, "a package that is cut off");
    }
    printf("      %s\n", error.c_str());

    // From memory, as in the browser. One that names a file outside is refused.
    fs::create_directories(root / "empty");
    Files files;
    const auto from = [](const std::vector<uint8_t>& all) {
        return [&all](uint64_t at, uint8_t* to, size_t count) { return memcpy(to, all.data() + at, count) != nullptr; };
    };
    const std::vector<uint8_t> good = make_archive(package_files()), hostile = make_archive({{"assets/../../x", bytes_of("x")}});
    check(files.open((root / "empty").u8string(), (root / "saves2").u8string(), error) && !files.exists("game.droid"), "an empty folder");
    check(!files.add_package(hostile.size(), from(hostile), error) && !files.exists("x"), "a package with a name that leads out of it");
    check(files.add_package(good.size(), from(good), error) && text(files, "Game.Droid") == "the game", "a package that is no file");
}

double seconds() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

void check_all(const std::string& game, const fs::path& unpacked) {
    Files files, plain;
    std::string error;
    const std::string saves = (unpacked / "test_system_package.saves").u8string();
    if (!files.open(game, saves, error) || !plain.open((unpacked / "assets").u8string(), saves, error)) return check(false, error);
    size_t count = 0, bytes = 0;
    double from_package = 0, from_folder = 0;
    std::set<std::string> folders = {""};
    for (const auto& entry : fs::recursive_directory_iterator(unpacked / "assets")) {
        std::string name = entry.path().lexically_relative(unpacked / "assets").generic_u8string();
        if (entry.is_directory()) {
            folders.insert(name);
            check(files.folder_exists(name), "the folder " + name);
            continue;
        }
        std::vector<uint8_t> one, other;
        double before = seconds();
        const bool good = files.read(name, one);
        from_package += seconds() - before;
        before = seconds();
        check(plain.read(name, other) && good && one == other && files.exists(name), name);
        from_folder += seconds() - before;
        for (char& letter : name) letter = letter == '/' ? '\\' : static_cast<char>(toupper(static_cast<unsigned char>(letter)));
        check(files.read(name, one) && one == other, name);
        count++;
        bytes += one.size();
    }
    for (const std::string& folder : folders) {
        for (const char* pattern : {"*", "*.png", "*.*", "?????*", "*a*"}) {
            for (const bool with_folders : {false, true}) {
                const std::string what = folder.empty() ? pattern : folder + "\\" + pattern;
                std::vector<std::string> found = files.find(what, with_folders);
                found.erase(std::remove(found.begin(), found.end(), Files::kPackage), found.end());
                check(found == plain.find(what, with_folders), "find " + what);
            }
        }
    }
    std::error_code ignored;
    fs::remove(saves, ignored);
    printf("      %zu files with %zu bytes in %zu folders are the same. All of them take %.0f ms from the package, %.0f ms from the folder\n",
           count, bytes, folders.size(), from_package * 1000, from_folder * 1000);
}

}  // namespace

int main(int count, char** arguments) {
    if (count == 4 && strcmp(arguments[1], "all") == 0) {
        check_all(arguments[2], fs::u8path(arguments[3]));
        return result();
    }
    const fs::path root = fs::path(count > 1 ? arguments[1] : ".") / "test_system_package.tmp";
    std::error_code ignored;
    fs::remove_all(root, ignored);
    check_places(root);
    check_custom(root);
    check_added(root);
    check_damaged(root);
    fs::remove_all(root, ignored);
    return result();
}
