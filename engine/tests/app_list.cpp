// The AppImage in the list of apps of a Linux desktop (app/app_list.h), in folders of its own.
#include "app/app_list.h"

#include <SDL_platform.h>

#include "tests/system_checks.h"

#if defined(__linux__) && !defined(__ANDROID__)
#include <signal.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <unistd.h>

#include <chrono>
#include <filesystem>
#include <vector>

#include "system/clock.h"
#include "system/real_files.h"

using namespace beyond;
namespace fs = std::filesystem;

namespace {

const std::string kHere = fs::current_path().u8string() + "/app_list.tmp", kData = kHere + "/share", kList = kData + "/applications/";
const std::string kOurs = kList + "io.github.saschb2b.beyond.desktop", kPicture = kData + "/icons/hicolor/256x256/apps/io.github.saschb2b.beyond.png";
const std::string kGame = kHere + "/a folder/The $game.AppImage", kOther = kHere + "/another/Game.AppImage";
const std::string kWords = "[Desktop Entry]\nType=Application\nName=The game\nExec=AppRun\nIcon=io.github.saschb2b.beyond\n";
const std::string kIsIn = "The game is in the list of apps now.", kIsOut = "The game is no longer in the list of apps.";
const std::string kNoWay = "The game cannot be put into the list of apps: ", kIsThere = "Another entry in the list of apps starts the game already.";

void write(const std::string& path, const std::string& text) {
    std::string error;
    check(make_folder(path.substr(0, path.rfind('/')), error) && write_file(path, {reinterpret_cast<const uint8_t*>(text.data()), text.size()}, error), path + ": " + error);
}

std::string read(const std::string& path) {
    std::vector<uint8_t> file;
    return read_file(path, file) ? std::string(file.begin(), file.end()) : "nothing";
}

// All files below the folder of the desktop.
std::string files() {
    std::string all;
    std::error_code problem;
    for (fs::recursive_directory_iterator file(kData, problem), end; !problem && file != end; file.increment(problem)) {
        if (!file->is_directory()) all += file->path().filename().u8string() + " ";
    }
    return all;
}

std::string entry(const std::string& starts, const std::string& version, const std::string& more = "") {
    std::string word = starts;
    if (const size_t dollar = word.find('$'); dollar != word.npos) word.insert(dollar, "\\\\");
    return "[Desktop Entry]\nType=Application\nName=The game\nExec=\"" + word + "\"\nIcon=" + kPicture + "\n" + more + "TryExec=" + starts +
           "\nX-DungeonsOfInfinityAndBeyond-Version=" + version + "\n";
}

// A PC with both files and nothing else.
void begin() {
    std::error_code unknown;
    fs::remove_all(kHere, unknown);
    write(kGame, "a game");
    write(kOther, "another");
    write(kHere + "/inside/io.github.saschb2b.beyond.desktop", kWords);
    write(kHere + "/inside/io.github.saschb2b.beyond.png", "a picture");
}

AppList::Request request(const std::string& version = "3.0.0", bool wanted = true, const std::string& image = kGame) {
    return {image, kHere + "/inside", kData, version, wanted, false};
}

void check_apply(const AppList::Request& request, bool can, const std::string& said, const std::string& ours, const std::string& what) {
    const AppList::Result result = AppList::apply(request);
    check(result.can == can, what + ": whether the player has a choice");
    check_same(result.said, said, what + ": for the log");
    check_same(read(kOurs), ours, what + ": our entry");
}

void check_once() {
    begin();
    check_apply(request(), true, kIsIn, entry(kGame, "3.0.0"), "the first start");
    check_same(read(kPicture), "a picture", "its picture");
    const auto before = fs::file_time_type::clock::now() - std::chrono::hours(1);
    for (const std::string& path : {kOurs, kPicture}) fs::last_write_time(path, before);
    check_apply(request(), true, "", entry(kGame, "3.0.0"), "the second start");
    for (const std::string& path : {kOurs, kPicture}) check(fs::last_write_time(path) == before, "the second start writes nothing: " + path);
    check_apply(request("3.0.1"), true, kIsIn, entry(kGame, "3.0.1"), "an update in its place");
    check(fs::last_write_time(kPicture) == before, "the picture is the same and stays");
    check_apply(request("3.0.0"), true, kIsIn, entry(kGame, "3.0.0"), "the older one in its place again");
    check_apply(request("3.0.0", false), true, kIsOut, "nothing", "off");
    check_same(files(), "", "nothing is left");
    check_apply(request("3.0.1", false), true, "", "nothing", "the next start, still off");
    check_apply(request("3.0.1"), true, kIsIn, entry(kGame, "3.0.1"), "on");
}

// Without FUSE an AppImage says so in a terminal and ends. In a list of apps nobody would see that.
void check_without_fuse() {
    begin();
    std::string unpacks = entry(kGame, "3.0.0");
    unpacks.insert(unpacks.find("\nIcon="), " --appimage-extract-and-run");
    AppList::Request asked = request();
    asked.unpacks = true;
    check_apply(asked, true, kIsIn, unpacks, "a system without FUSE");
    check_apply(asked, true, "", unpacks, "its second start");
    unpacks.replace(unpacks.find("Version=3.0.0"), 13, "Version=3.0.1");
    check_apply(request("3.0.1"), true, kIsIn, unpacks, "an update, whatever is there now");
}

void check_other_places() {
    begin();
    AppList::apply(request("3.0.0", true, kOther));
    check_apply(request("3.0.0"), true, "", entry(kOther, "3.0.0"), "a copy of the same version");
    check_apply(request("3.0.0-beta.2"), true, "", entry(kOther, "3.0.0"), "an older version beside it");
    check_apply(request("3.0.1"), true, kIsIn, entry(kGame, "3.0.1"), "a newer version beside it");
    fs::rename(kGame, kHere + "/moved.AppImage");
    check_apply(request("3.0.0", true, kOther), true, kIsIn, entry(kOther, "3.0.0"), "the newer one is gone, and the older one is there");
    fs::remove(kOther);
    check_apply(request("3.0.0", true, kHere + "/moved.AppImage"), true, kIsIn, entry(kHere + "/moved.AppImage", "3.0.0"), "the file was moved");
    check_apply(request("3.0.0", false, kOther), true, kIsOut, "nothing", "off, whatever file it starts");
    fs::create_directory_symlink(kHere + "/a folder", kHere + "/link");
    begin();
    fs::create_directory_symlink(kHere + "/a folder", kHere + "/link");
    AppList::apply(request("3.0.0", true, kHere + "/link/The $game.AppImage"));
    check_apply(request(), true, "", entry(kHere + "/link/The $game.AppImage", "3.0.0"), "the same file by another way");
}

// Entries of others. Those that start this file are enough.
void check_others() {
    begin();
    fs::create_symlink(kGame, kHere + "/short");
    const std::string head = "[Desktop Entry]\nType=Application\nName=Mine\n", in_quotes = "\"" + kHere + "/a folder/The \\\\$game.AppImage\"";
    for (const std::string& exec : {in_quotes, in_quotes + " %U", "env LANG=C mangohud " + in_quotes + " --window", kHere + "/short", "sh -c 'sleep 1; \"" + kGame + "\"'"}) {
        write(kList + "mine.desktop", head + "Exec=" + exec + "\n");
        check_apply(request(), false, kIsThere, "nothing", "there is already " + exec);
        check_same(files(), "mine.desktop ", "nothing else came");
        check_apply(request("3.0.0", false), false, kIsThere, "nothing", "off changes nothing for " + exec);
    }
    const std::string starts = "Exec=" + in_quotes + "\n";
    const std::string another = head + "Exec=\"" + kOther + "\"\n", hidden = head + starts + "NoDisplay=true\n", action = head + "Exec=one\n[Desktop Action two]\n" + starts;
    for (const std::string& text : {another, hidden, action, starts, std::string()}) {
        write(kList + "mine.desktop", text);
        check_apply(request(), true, kIsIn, entry(kGame, "3.0.0"), "that does not start it: " + text);
        check_apply(request("3.0.0", false), true, kIsOut, "nothing", "and off");
        check_same(read(kList + "mine.desktop"), text, "it is as it was");
    }
    AppList::apply(request("3.0.0", true, kOther));
    write(kList + "mine.desktop", head + starts);
    check_apply(request("3.0.1"), true, kIsThere, entry(kOther, "3.0.0"), "ours starts another file, and somebody else's this one");
    fs::remove(kOther);
    check_apply(request("3.0.1"), false, kIsThere, "nothing", "that file is gone");
    fs::remove(kList + "mine.desktop");
    check(mkfifo((kList + "pipe.desktop").c_str(), 0600) == 0 && fs::create_directory(kList + "folder.desktop"), "things that are no entries");
    fs::create_symlink(kHere + "/nowhere", kList + "nowhere.desktop");
    check_apply(request(), true, kIsIn, entry(kGame, "3.0.0"), "among these");
}

// What the player has done with our entry, or what only has its name.
void check_hands_off() {
    const std::string taken = "Somebody else has put a file with the name of our entry into the list of apps.", foreign = "[Desktop Entry]\nExec=something\n";
    begin();
    for (const bool wanted : {true, false}) {
        write(kOurs, foreign);
        check_apply(request("3.0.0", wanted), false, taken, foreign, "a file with our name");
        fs::remove(kOurs);
        fs::create_symlink(kHere + "/nowhere", kOurs);
        check_apply(request("3.0.0", wanted), false, taken, "nothing", "a link that leads to nothing");
        check(fs::is_symlink(kOurs), "it is still there");
        fs::remove(kOurs);
        write(kHere + "/kept.desktop", entry(kGame, "2.0.0"));
        fs::create_symlink(kHere + "/kept.desktop", kOurs);
        check_apply(request("3.0.0", wanted), false, taken, entry(kGame, "2.0.0"), "a link to our own words");
        fs::remove(kOurs);
    }
    const std::string hidden = entry(kGame, "3.0.0", "NoDisplay=true\n");
    write(kOurs, hidden);
    check_apply(request("3.0.1"), true, "", hidden, "the player has hidden it");
    check_apply(request("3.0.1", false), true, kIsOut, "nothing", "and turned it off as well");
    std::string changed = entry(kGame, "3.0.0");
    changed.insert(changed.find("\"" + kHere), "env LANG=C mangohud ");
    write(kOurs, changed);
    check_apply(request("3.0.0"), true, "", changed, "the player starts it in another way");
    changed.replace(changed.find("Version=3.0.0"), 13, "Version=3.0.1");
    check_apply(request("3.0.1"), true, kIsIn, changed, "also after an update");
    begin();
    write(kPicture, "somebody's");
    std::string by_name = entry(kGame, "3.0.0");
    by_name.replace(by_name.find(kPicture), kPicture.size(), "io.github.saschb2b.beyond");
    check_apply(request(), true, kIsIn, by_name, "somebody else's picture has our name");
    check_apply(request("3.0.1"), true, kIsIn, std::string(by_name).replace(by_name.find("3.0.0"), 5, "3.0.1"), "and after an update");
    check_apply(request("3.0.1", false), true, kIsOut, "nothing", "off");
    check_same(read(kPicture), "somebody's", "it is as it was");
}

void check_failures() {
    begin();
    const std::string percent = kHere + "/50%.AppImage";
    write(percent, "a game");
    check_apply(request("3.0.0", true, percent), false, kNoWay + "an entry cannot name its place", "nothing", "a path that no desktop starts");
    check_same(files(), "", "nothing came of it");
    fs::rename(kHere + "/inside", kHere + "/gone");
    check_apply(request(), false, kNoWay + "the AppImage has no entry for it", "nothing", "its folder is gone");
    fs::rename(kHere + "/gone", kHere + "/inside");
    for (const char* const place : {"/applications", "/icons"}) {
        fs::create_directories(kData);
        fs::create_symlink(kHere + "/nowhere", kData + place);
        const AppList::Result result = AppList::apply(request());
        check(!result.can && result.said.rfind(kNoWay, 0) == 0, std::string("a link to nothing in the place of ") + place + ": " + result.said);
        check_same(files(), std::string(place).substr(1) + " ", "it is as it was");
        fs::remove_all(kData);
    }
    fs::create_directories(kList);
    rlimit before, less;
    getrlimit(RLIMIT_FSIZE, &before);
    for (const rlim_t most : {5, 20}) {  // bytes of a file: less than the picture has, and less than the entry has
        less = before;
        less.rlim_cur = most;
        signal(SIGXFSZ, SIG_IGN);
        setrlimit(RLIMIT_FSIZE, &less);
        const AppList::Result result = AppList::apply(request());
        setrlimit(RLIMIT_FSIZE, &before);
        check(!result.can && result.said.rfind(kNoWay, 0) == 0, "a full disk: " + result.said);
        check_same(files(), "", "nothing is left of it");
    }
    if (geteuid() == 0) return;  // Nothing is forbidden to root
    fs::permissions(kData, fs::perms::owner_read | fs::perms::owner_exec);
    fs::permissions(kList, fs::perms::owner_read | fs::perms::owner_exec);
    check_apply(request(), false, kNoWay + "Permission denied", "nothing", "a folder that must not be written to");
    fs::permissions(kData, fs::perms::owner_all);
    fs::permissions(kList, fs::perms::owner_all);
}

// As the program does it: in a thread, and the player chooses anew before that is ready.
void check_beside_the_game() {
    begin();
    AppListTalk talk;
    const auto until = [&](AppList& list, const auto& is_so) {
        for (const double end = Clock::now() + 20; !is_so() && Clock::now() < end; Clock::sleep(0.001)) list.work(talk);
        return is_so();
    };
    {
        AppList list;
        list.open(request());
        for (int i = 0; i < 3; i++) list.work(talk);
        check(!talk.can && files().empty(), "nothing happens before the title is there");
        list.start();
        check(until(list, [&] { return talk.can; }), "then the player has a choice");
        check_same(read(kOurs), entry(kGame, "3.0.0"), "and the entry is there");
        for (int i = 0; i < 101; i++) {
            talk.wanted = i % 2 == 1;
            if (i % 3 == 0) list.work(talk);
        }
        check(until(list, [&] { return !talk.wanted && read(kOurs) == "nothing"; }), "the last choice counts");
        list.work(talk, true);  // what it may still be doing
        talk.wanted = true;
        list.work(talk, true);
        check_same(read(kOurs), entry(kGame, "3.0.0"), "a test sees it at once");
        talk.wanted = false;
        list.work(talk);
        talk.wanted = true;
        list.work(talk);
        talk.wanted = false;
        list.work(talk);
    }
    check_same(read(kOurs), "nothing", "the end of the program waits for it");
    {
        AppList list;
        list.open(request());
        list.start();
    }
    check_same(read(kOurs), entry(kGame, "3.0.0"), "also when the title has just come");
    AppList nothing;
    talk = {};
    nothing.open({});
    nothing.start();
    nothing.work(talk, true);
    check(!talk.can, "a program that is no AppImage has no choice");
}

}  // namespace

int main() {
    check_once();
    check_without_fuse();
    check_other_places();
    check_others();
    check_hands_off();
    check_failures();
    check_beside_the_game();
    std::error_code unknown;
    fs::remove_all(kHere, unknown);
    return beyond::result();
}

#else

int main() { return beyond::result(); }

#endif
