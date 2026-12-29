// The log of the program and that of the start before, in a folder of their own: app/home.h.
#include "app/home.h"

#include <filesystem>
#include <string>
#include <vector>

#include "core/log.h"
#include "system/platform.h"
#include "system/real_files.h"
#include "tests/system_checks.h"

using namespace beyond;

namespace {

const std::string kFolder = "app_home.tmp";

std::string read(const std::string& name) {
    std::vector<uint8_t> file;
    return read_file(kFolder + "/" + name, file) ? std::string(file.begin(), file.end()) : "nothing";
}

// A start that says this and then ends without a word, like a program that somebody has killed. `end`: how the start before has ended, and `place` what this
// one says about where that was.
void start(const std::string& words, const std::string& end, const std::string& place = {}) {
    const bool lost = end == "early" || end == "cut" || end == "crash";
    const std::string before = read("log.txt");
    Options options;
    options.data = kFolder;
    options.saves = kFolder + "/savedata";
    {
        Home home;
        home.open(options);
        check(log_file() != nullptr && options.log == kFolder + "/log.txt", words + ": it has a log: " + options.log);
        log_line("%s", words.c_str());
    }
    check(log_file() == nullptr, words + ": the log is closed");
    check_same(read("log-before.txt"), before, words + ": the log of the start before");
    check_same(options.log_before, lost ? kFolder + "/log-before.txt" : "", words + ": whether that one matters");
    check_same(options.last_end, end, words + ": how that one has ended");
    check(options.crashed == (end == "crash"), words + ": whether that one has crashed");
    const std::string log = read("log.txt"), says_so = "The start before did not end by itself." + place + " What it said is in log-before.txt\n";
    check(log.rfind("Dungeons of Infinity and Beyond ", 0) == 0, words + ": it begins with the version: " + log);
    check_same(log.substr(log.find('\n') + 1), (lost ? says_so : "") + words + "\n", words + ": the rest of the log");
}

// Only one program plays with these saves. The second one has changed nothing when it hears of that, and tests may always look.
void check_second() {
    const std::string before = read("log.txt");
    Options options;
    options.data = kFolder;
    Options other = options, looks = options, third = options;
    looks.hidden = true;
    {
        Home home, second, test;
        check(home.open(options), "the first one plays");
        log_line("The first one.");
        const std::string log = read("log.txt");
        check(!second.open(other), "the second one hears of it");
        check(read("log.txt") == log && read("log-before.txt") == before && other.folder.empty(), "the second one has changed nothing");
        check(test.open(looks), "a test looks at the same folder");
        home.leave_saves();
        check(second.open(third), "the first one has let them go");
    }
    Options again;
    again.data = kFolder;
    Home home, second;
    check(home.open(again) && second.open(other, true), "one that cannot tell anybody goes on");
#if !defined(_WIN32)  // which can always show its box, and lets nobody read a log that is open
    check(read("log.txt").find("Another program has these saves open.") != std::string::npos, "and its log says so: " + read("log.txt"));
#endif
}

// What holds the saves on Windows is a file, and one that a power cut has left there holds nothing, also if nobody may write into it.
void check_left_lock() {
    namespace fs = std::filesystem;
    const fs::path left = kFolder + "/savedata/beyond.lock";
    std::string error;
    std::error_code unknown;
    check(write_file(left.string(), {}, error), "a lock of a program that has gone: " + error);
    fs::permissions(left, fs::perms::owner_read, unknown);
    Options options;
    options.data = kFolder;
    check(Home().open(options), "it keeps nobody out");
    fs::permissions(left, fs::perms::owner_all, unknown);
    fs::remove(left, unknown);
}

// Players send us their log. It does not say who they are.
void check_privacy() {
#if defined(_WIN32)
    const std::string variable = "USERPROFILE", home = "C:\\Users\\otto";
#else
    const std::string variable = "HOME", home = "/home/otto";
#endif
    const std::string before = environment(variable);
    set_environment(variable, home);
    {
        Options options;
        options.data = kFolder;
        Home start;
        start.open(options);
        log_line("%s/beyond/data_r.cache cannot be kept for the next start", home.c_str());
    }
    check(read("log.txt").find("\n~/beyond/data_r.cache cannot be kept") != std::string::npos, "no line says it: " + read("log.txt"));
    check(log_home() == nullptr, "it is forgotten with the log");
    set_environment(variable, before);
}

void write(const std::string& name, const std::string& text) {
    std::string error;
    check(write_file(kFolder + "/" + name, {reinterpret_cast<const uint8_t*>(text.data()), text.size()}, error), name + " is there: " + error);
}

// What the game has kept of the player's choices for the window counts from the first picture on.
void check_choices(const std::string& text, bool window, bool hdr, float white, float light = 0) {
    write("savedata/options.ini", text);
    Options options;
    options.data = kFolder;
    options.saves = kFolder + "/savedata";
    Home home;
    home.open(options);
    check(options.window == window && options.hdr.wanted == hdr && options.hdr.white == white && options.hdr.light == light,
          "chosen with " + text + " are: " + (options.window ? "a window" : "the whole display") + (options.hdr.wanted ? ", HDR, " : ", no HDR, ") + std::to_string(options.hdr.white));
}

// Whoever has HDR and gets a program that ends in its first pictures starts the next one without, and all others until HDR is chosen again.
void check_hdr(const std::string& said, bool stays) {
    const std::string wanted = "[Display]\r\nHDR=\"1.000000\"\r\nFullScreen=\"0\"\r\n";
    const std::string off = "[Display]\r\nHDR=\"0.000000\"\r\nFullScreen=\"0\"\r\n";
    write("savedata/options.ini", wanted);
    write("log.txt", "The start before.\n" + said);
    Options options;
    options.data = kFolder;
    options.saves = kFolder + "/savedata";
    Home home;
    home.open(options);
    check(options.hdr.wanted == stays && options.window, "HDR " + std::string(stays ? "stays" : "is off") + " after: " + said);
    check_same(read("savedata/options.ini"), stays ? wanted : off, "and is kept so after: " + said);
}

}  // namespace

int main() {
    std::error_code unknown;
    std::filesystem::remove_all(kFolder, unknown);
    const std::string ends = kProgramEnds, rests = kAppRests, shows = std::string(kStarted) + "first page after 0.1 s, its first picture after 2.0 s";
    start("The first one.\n" + ends + "\nIts last report.", "none");
    start("One that somebody kills before the game is there.", "ended");
    start(ends, "early");
    start("It says so once.\n" + rests, "ended");
    start("Phones may end an app in the background,\n" + rests + "\nbut not when it is back.\n" + shows, "closed");
    start("Now it says so.\n" + shows + "\n" + rests + "\n" + ends, "cut");
    start("The next one dies.\n" + shows + "\n" + kIsAt + "Title: Low\n" + kIsAt + "The forest: Low, 640 x 480\n" + kCrashes + " at 0x1234", "ended");
    start(ends, "crash", " It was at The forest: Low, 640 x 480.");
    start("And this one ended.", "ended");
    check_second();
    check_left_lock();
    check_privacy();
    std::filesystem::create_directories(kFolder + "/savedata", unknown);
    check_choices("", false, HdrChoice::kAtFirst, 0);
    check_choices("[Display]\r\nFullScreen=\"0\"\r\n", true, HdrChoice::kAtFirst, 0);
    check_choices("[Display]\r\nFullScreen=\"1.000000\"\r\nHDR=\"0.000000\"\r\nHDRWhite=\"150.000000\"\r\nHDRLight=\"600.000000\"\r\n", false, false, 150, 600);
    check_choices("[Audio]\r\nHDR=\"0\"\r\n", false, HdrChoice::kAtFirst, 0);
    const std::string begins = std::string(kHdrBegins) + "\n", holds = std::string(kHdrHolds) + "\n";
    const std::string crashes = std::string(kCrashes) + " with signal 11\n";
    check_hdr(begins, false);
    check_hdr(begins + crashes, false);
    check_hdr(begins + holds + begins + crashes, false);
    check_hdr(begins + holds + crashes, true);
    check_hdr(begins + ends + "\n", true);
    check_hdr(begins + rests + "\n", true);
    check_hdr(crashes, true);
    // Where it is on as delivered there may be no such file yet.
    std::filesystem::remove(kFolder + "/savedata/options.ini", unknown);
    write("log.txt", "The start before.\n" + begins);
    Options first;
    first.data = kFolder;
    first.saves = kFolder + "/savedata";
    check(Home().open(first) && !first.hdr.wanted, "HDR is off after a first start that ended with it");
    check_same(read("savedata/options.ini"), "[Display]\r\nHDR=\"0.000000\"\r\n", "and that is kept");
    std::filesystem::remove_all(kFolder, unknown);
    return result();
}
