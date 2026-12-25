// The log of the program and that of the start before, in a folder of their own: app/home.h.
#include "app/home.h"

#include <filesystem>
#include <string>
#include <vector>

#include "core/log.h"
#include "system/real_files.h"
#include "tests/system_checks.h"

using namespace beyond;

namespace {

const std::string kFolder = "app_home.tmp";

std::string read(const std::string& name) {
    std::vector<uint8_t> file;
    return read_file(kFolder + "/" + name, file) ? std::string(file.begin(), file.end()) : "nothing";
}

// A start that says this and then ends without a word, like a program that somebody has killed. `lost`: the start before did not end by itself.
void start(const std::string& words, bool lost) {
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
    const std::string log = read("log.txt"), says_so = "The start before did not end by itself. What it said is in log-before.txt\n";
    check(log.rfind("Dungeons of Infinity and Beyond ", 0) == 0, words + ": it begins with the version: " + log);
    check_same(log.substr(log.find('\n') + 1), (lost ? says_so : "") + words + "\n", words + ": the rest of the log");
}

// What the game has kept of the player's choices for the window counts from the first picture on.
void check_choices(const std::string& text, bool window, bool hdr, float white) {
    std::string error;
    check(write_file(kFolder + "/savedata/options.ini", {reinterpret_cast<const uint8_t*>(text.data()), text.size()}, error), "the options are there: " + error);
    Options options;
    options.data = kFolder;
    options.saves = kFolder + "/savedata";
    Home home;
    home.open(options);
    check(options.window == window && options.hdr.wanted == hdr && options.hdr.white == white,
          "chosen with " + text + " are: " + (options.window ? "a window" : "the whole display") + (options.hdr.wanted ? ", HDR, " : ", no HDR, ") + std::to_string(options.hdr.white));
}

}  // namespace

int main() {
    std::error_code unknown;
    std::filesystem::remove_all(kFolder, unknown);
    const std::string ends = kProgramEnds, rests = kAppRests;
    start("The first one.\n" + ends + "\nIts last report.", false);
    start("One that somebody kills.", false);
    start(ends, true);
    start("It says so once.\n" + rests, false);
    start("Phones may end an app in the background,\n" + rests + "\nbut not when it is back.", false);
    start("Now it says so.\n" + rests + "\n" + ends, true);
    start("And this one ended.", false);
    std::filesystem::create_directories(kFolder + "/savedata", unknown);
    check_choices("", false, true, 0);
    check_choices("[Display]\r\nFullScreen=\"0\"\r\n", true, true, 0);
    check_choices("[Display]\r\nFullScreen=\"1.000000\"\r\nHDR=\"0.000000\"\r\nHDRWhite=\"150.000000\"\r\n", false, false, 150);
    check_choices("[Audio]\r\nHDR=\"0\"\r\n", false, true, 0);
    std::filesystem::remove_all(kFolder, unknown);
    return result();
}
