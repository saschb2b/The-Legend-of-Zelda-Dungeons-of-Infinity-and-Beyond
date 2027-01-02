// The log of the program and that of the start before, in a folder of their own: app/home.h.
#include "app/home.h"

#include <filesystem>
#include <string>
#include <vector>

#include "app/display_trial.h"
#include "core/log.h"
#include "system/files.h"
#include "system/platform.h"
#include "system/real_files.h"
#include "system/window.h"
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

// Only the launcher has this folder. With its setup disabled, there are no arguments.
void check_launcher() {
    const std::string mesa = environment("MESA_SHADER_CACHE_DIR"), nvidia = environment("__GL_SHADER_DISK_CACHE_PATH");
    for (const bool with_args : {true, false}) {
        const std::string data = kFolder + (with_args ? "/chosen" : "/without arguments");
        set_environment("RECOMPLAUNCHER", with_args ? "1" : "");
        set_environment("RECOMPLAUNCHER_DATA", with_args ? "" : data);
        Options options;
        if (with_args) options.data = data;
        Home home;
        check(home.open(options), "the launcher opens the game");
        check(options.folder == data && options.saves == data + "/savedata" && options.log == data + "/log.txt", "all in the launcher folder");
        check(options.keep == data + "/cache" && std::filesystem::is_directory(options.keep), "a separate folder for caches");
        check(environment("MESA_SHADER_CACHE_DIR") == options.keep && environment("__GL_SHADER_DISK_CACHE_PATH") == options.keep, "driver caches");
    }
    set_environment("RECOMPLAUNCHER_DATA", "");
    set_environment("MESA_SHADER_CACHE_DIR", mesa);
    set_environment("__GL_SHADER_DISK_CACHE_PATH", nvidia);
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

#ifdef __APPLE__
void check_driver(const std::string& display, bool tries, bool slow, bool flat) {
    write("savedata/options.ini", "[Display]\r\n" + display);
    Options options;
    options.data = kFolder;
    options.saves = kFolder + "/savedata";
    Options test;
    test.saves = options.saves;
    Home::read_driver(test);
    check(test.driver.needs_picture() == tries && test.driver.slow() == slow && test.driver.flat() == flat, "the title in a test with " + display);
    Home home;
    home.open(options);
    check(options.driver.needs_picture() == tries && options.driver.slow() == slow && options.driver.flat() == flat, "the first drawing with " + display);
    if (!tries) return;
    const std::string before = read("savedata/options.ini");
    Files files;
    std::string error;
    check(files.open(kFolder, options.saves, error), "the game opens the settings");
    DriverTrial late = options.driver;
    for (int i = 0; i < DriverTrial::kCount; ++i) late.took(DriverTrial::kLimit / DriverTrial::kCount, 1);
    Home::keep_driver(late, files);
    check(late.slow() && late.flat() && files.settle(error) && read("savedata/options.ini") == before, "the slow choice belongs to the game");
    for (int i = 0; i < DriverTrial::kCount; ++i) options.driver.took(0.125, 0.125);
    Home::keep_driver(options.driver, files);
    check(files.settle(error), "the quick result reaches the disk");
    home.close();
    check_same(read("savedata/options.ini"), before + "HD2DSlow=\"0\"\r\n", "a quick driver keeps every choice and measurement");
    Options next;
    next.data = kFolder;
    home.open(next);
    check(!next.driver.needs_picture() && !next.driver.slow() && next.driver.flat() == flat, "the next start remembers a quick driver");
}
#endif

// Whoever has HDR and gets a program that ends in its first pictures starts the next one without, and all others until HDR is chosen again.
void check_hdr(const std::string& said, bool stays) {
    const std::string wanted = "[Display]\r\nHDR=\"1.000000\"\r\nHDRLight=\"0.000000\"\r\nFullScreen=\"0\"\r\n";
    const std::string off = "[Display]\r\nHDR=\"0.000000\"\r\nHDRLight=\"0.000000\"\r\nFullScreen=\"0\"\r\n";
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

// Where few chips have shown it yet it is on trial when it comes by itself (app/hdr_trial.h). A start finds `notes` of the one before and `file` as options.ini, and
// leaves the other two behind.
void check_trial(const std::string& notes, const std::string& file, bool wanted, const std::string& kept, const std::string& notes_after, bool by_test = false) {
    write("savedata/options.ini", file);
    write("hdr.txt", notes);
    Options options;
    options.data = kFolder;
    options.saves = kFolder + "/savedata";
    options.hidden = by_test;
    const std::string what = "HDR with " + file + (notes.empty() ? "" : " after " + notes);
    {
        Home home;
        home.open(options);
    }
    check(options.hdr.wanted == wanted && options.tries_hdr == !by_test, what + (options.hdr.wanted ? " is on" : " is off"));
    check_same(read("savedata/options.ini"), kept, what + ": the choices after that");
    check_same(read("hdr.txt"), notes_after, what + ": the notes after that");
    const bool says_so = read("log.txt").find("nobody played on with it") != std::string::npos;
    check(says_so == (!by_test && !wanted && notes.find("on trial") == 0), what + ": whether the log says why");
}

// As on Windows, which had no row for it up to beta.7.
void check_trials() {
    const std::string before = environment("BEYOND_OPENGL");
    set_environment("BEYOND_OPENGL", "hdr");
    const std::string off = "[Display]\r\nHDR=\"0.000000\"\r\nHDRWhite=\"0.000000\"\r\n", chosen = off + "HDRLight=\"0.000000\"\r\n";  // the second since beta.8
    const std::string light = "HDRLight=\"0.000000\"\r\n", on = "[Display]\r\nHDR=\"1.000000\"\r\nHDRWhite=\"250.000000\"\r\n" + light;
    const std::string on_after = "[Display]\r\nHDR=\"0.000000\"\r\nHDRWhite=\"250.000000\"\r\n" + light;
    write("log.txt", "The start before.\n" + std::string(kProgramEnds) + "\n");
    check_trial("", "", true, "", "");
    check_trial("", off, true, "[Display]\r\nHDRWhite=\"0.000000\"\r\n", "");  // "Defaults" of beta.7
    check_trial("", chosen, false, chosen, "");
    check_trial("", on, true, on, "");
    check_trial("good on a chip\n", "", true, "", "good on a chip\n");
    // It does not matter how that start ended, nor whether somebody had chosen it before.
    const std::string black = "on trial, moved 0\n", none = "[Display]\r\nHDR=\"0.000000\"\r\nHDRLight=\"0.000000\"\r\n";
    check_trial(black, "", false, none, "nothing");
    check_trial(black + "good on a chip\n", on, false, on_after, "good on a chip\n");
    check_trial(black, off, false, "[Display]\r\nHDRWhite=\"0.000000\"\r\nHDR=\"0.000000\"\r\nHDRLight=\"0.000000\"\r\n", "nothing");
    // Its pictures were seen to move, for the second time in a row and for the third. 3.0.0 did not look, and whoever comes from there has one more try.
    check_trial("on trial, moved 2\n", "", true, "", "on trial, moved 2\n");
    check_trial("on trial, moved 3\n", "", false, none, "nothing");
    check_trial("on trial\n", "", true, "", "on trial\n");
    // A test looks, and changes nothing.
    check_trial(black, off, false, off, black, true);
    check_trial(black, "", true, "", black, true);
    remove_file(kFolder + "/hdr.txt");
    set_environment("BEYOND_OPENGL", before);
}

// Somebody may have chosen a display option with which the game dies (app/display_trial.h). A start finds `kept` in display.txt, `said` at the end of the last
// log and `chosen` among other options. It leaves the first and the last of them behind, and touches nothing else.
const std::string kAbove = "[Audio]\r\nMusicVol=\"0.700000\"\r\n[Display]\r\nFullScreen=\"0.000000\"\r\nHD2DMeasured=\"1 2 1 0 0 2\"\r\n";
const std::string kBelow = "[Controls]\r\nLookSpeed=\"7.000000\"\r\n";

std::string option(const std::string& key, int value) { return key + "=\"" + std::to_string(value) + ".000000\"\r\n"; }

void check_display(const std::string& what, const std::string& kept, const std::string& said, const std::string& chosen, const std::string& kept_after,
                   const std::string& chosen_after, bool by_test = false) {
    remove_file(kFolder + "/display.txt");
    if (kept != "nothing") write("display.txt", kept);
    write("log.txt", "The start before.\n" + said);
    write("savedata/options.ini", kAbove + chosen + kBelow);
    write("savedata/Users", "the players");
    Options options;
    options.data = kFolder;
    options.saves = kFolder + "/savedata";
    options.hidden = by_test;
    check(Home().open(options), what + ": the game begins");
    check_same(read("savedata/options.ini"), kAbove + chosen_after + kBelow, what + ": the options");
    check_same(read("display.txt"), kept_after, what + ": what has worked");
    check_same(read("savedata/Users"), "the players", what + ": the saves");
}

void check_displays() {
    const std::string high = option("HD2DQuality", 3) + option("HD2DBlur", 9), low = option("HD2DQuality", 1) + option("HD2DBlur", 0), flat = option("HD2D", 0);
    const std::string crashes = std::string(kCrashes) + " with signal 11\n", shows = std::string(kStarted) + "its first picture after 2.0 s\n";
    const std::string still = "The longest standstills in the first 20 seconds: 900 ms after 1.0 s\n", ends = std::string(kProgramEnds) + "\n";
    const std::string begins = std::string(kDisplayBegins) + "\n" + shows + still, holds = begins + kDisplayHolds + "\n";
    const auto failed = [](int times) { return "[Starts]\r\nFailed=\"" + std::to_string(times) + "\"\r\n"; };
    // Up to 3.4.0 nothing is known but the log.
    for (const std::string& end : {crashes, std::string(), shows, shows + crashes}) check_display("locked out after: " + end, "nothing", end, high + flat, failed(1), flat);
    check_display("what asks for less than a new game", "nothing", crashes, low, failed(1), low);
    const std::string worked = "[Display]\nHD2DQuality=3.000000\nHD2DBlur=9.000000\n";
    check_display("a handheld has ended it after a while", "nothing", shows + still, high, worked, high);
    check_display("a good end", "nothing", shows + ends, high, worked, high);
    check_display("a crash after a while", "nothing", shows + still + crashes, high, "nothing", high);
    check_display("and the first start after that", "nothing", begins + crashes, high, failed(1), "");
    // Somebody has changed something after it had worked.
    const std::string before = "[Display]\nHD2DBlur=3.000000\n";
    check_display("a change and a crash", before, holds + crashes, high, before, option("HD2DBlur", 3));
    check_display("a change right after the start", before, begins, high, "[Display]\r\nHD2DBlur=3.000000\r\n" + failed(1), option("HD2DBlur", 3));
    check_display("a change and a good end", before, holds + ends, high, before, high);
    // Whatever asks for less cannot have been the reason.
    check_display("a change to the flat view", before, holds + crashes, flat, before, flat);
    const std::string light = "[Display]\nHD2D=0.000000\nExtendedView=2.000000\n";
    check_display("and one from it", light, holds + crashes, option("HD2D", 1) + option("ExtendedView", 1), light, flat + option("ExtendedView", 2));
    // Nobody has, but an update may have broken it.
    check_display("a crash in the middle of an adventure", worked, holds + crashes, high, worked, high);
    std::string notes = worked;
    for (int times = 1; times < 3; times++) {
        check_display("it has worked before", notes, begins, high, "[Display]\r\nHD2DQuality=3.000000\r\nHD2DBlur=9.000000\r\n" + failed(times), high);
        notes = read("display.txt");
    }
    check_display("but three times in a row it has not", notes, begins, high + flat, failed(3), flat);
    check_display("nor with the lowest quality", failed(2), begins, low + flat, failed(3), flat);
    check_display("a test", "nothing", crashes, high, "nothing", high, true);
}

void check_display_trial() {
    remove_file(kFolder + "/display.txt");
    write("savedata/options.ini", kAbove + kBelow);
    Files files;
    std::string error;
    check(files.open(kFolder, kFolder + "/savedata", error), "the game opens its files: " + error);
    const auto choose = [&](const std::string& text) { check(files.write("options.ini", {reinterpret_cast<const uint8_t*>(text.data()), text.size()}, error), error); };
    DisplayTrial trial;
    const auto show = [&](int pictures, bool counts = true) {
        for (int i = 0; i < pictures; i++) trial.shown(counts, files);
        return read("display.txt");
    };
    check_same(show(DisplayTrial::kEnough), "nothing", "a test keeps nothing");
    trial.start(kFolder, kFolder + "/savedata");
    check_same(show(DisplayTrial::kEnough - 1), "nothing", "one picture too few");
    check_same(show(DisplayTrial::kEnough, false), "nothing", "pages and pictures without all shaders do not count");
    check_same(show(1), "[Display]\n", "a new game has worked");
    choose(kAbove + option("HD2DBlur", 9) + kBelow);
    check_same(show(DisplayTrial::kEnough - 1), "[Display]\n", "a choice is on trial");
    choose(kAbove + option("HD2DBlur", 9));
    check_same(show(1), "[Display]\nHD2DBlur=9.000000\n", "and has worked, whatever else has changed");
    // The next start has found a few that went wrong.
    write("display.txt", "[Display]\r\nHD2DBlur=9.000000\r\n[Starts]\r\nFailed=\"2\"\r\n");
    trial = {};
    trial.start(kFolder, kFolder + "/savedata");
    check_same(show(DisplayTrial::kEnough), "[Display]\nHD2DBlur=9.000000\n", "they are forgotten as soon as one goes well");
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
    check_launcher();
    std::filesystem::create_directories(kFolder + "/savedata", unknown);
#ifdef __APPLE__
    check_driver("", true, false, false);
    check_driver("HD2D=\"1\"\r\n", true, false, false);
    check_driver("HD2D=\"0\"\r\nHD2DSlow=\"1.000000\"\r\n", false, true, true);
    check_driver("HD2D=\"1.000000\"\r\nHD2DSlow=\"2.000000\"\r\n", false, true, false);
    const std::string measured = "HD2DMeasured=\"1 2 1 0 0 2\"\r\n";
    check_driver(measured, true, false, false);
    for (const std::string view : {"1", "0"}) {
        const std::string old = "HD2D=\"" + view + "\"\r\n" + measured;
        check_driver(old, true, false, view == "0");
        check_driver(old + "HD2DSlow=\"0\"\r\n", false, false, view == "0");
        check_driver(old + "HD2DSlow=\"2\"\r\n", false, true, view == "0");
    }
    check_driver("HD2DSlow=\"0\"\r\n", false, false, false);
#endif
    check_choices("", false, HdrChoice::kAtFirst, 0);
    check_choices("[Display]\r\nFullScreen=\"0\"\r\n", true, HdrChoice::kAtFirst, 0);
    check_choices("[Display]\r\nFullScreen=\"1.000000\"\r\nHDR=\"0.000000\"\r\nHDRWhite=\"150.000000\"\r\nHDRLight=\"600.000000\"\r\n", false, false, 150, 600);
    // Before beta.8 an Off had no HDRLight. On Windows there was no such row, so nobody has chosen it there.
    check_choices("[Display]\r\nHDR=\"0.000000\"\r\n", false, Window::has_new_hdr(), 0);
    check_trials();
    check_choices("[Audio]\r\nHDR=\"0\"\r\n", false, HdrChoice::kAtFirst, 0);
    check_displays();
    check_display_trial();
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
    const std::string light = Window::has_new_hdr() ? "HDRLight=\"0.000000\"\r\n" : "";
    check_same(read("savedata/options.ini"), "[Display]\r\nHDR=\"0.000000\"\r\n" + light, "and that is kept");
    std::filesystem::remove_all(kFolder, unknown);
    return result();
}
