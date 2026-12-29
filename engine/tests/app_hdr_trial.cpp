// HDR that comes by itself is on trial until somebody plays on with it: app/hdr_trial.h.
#include "app/hdr_trial.h"

#include <filesystem>
#include <string>
#include <vector>

#include "system/real_files.h"
#include "tests/system_checks.h"

using namespace beyond;

namespace {

const std::string kFolder = "app_hdr_trial.tmp", kOne = "Radeon One", kOther = "GeForce/PCIe/SSE2";

std::string notes() {
    std::vector<uint8_t> file;
    return read_file(kFolder + "/hdr.txt", file) ? std::string(file.begin(), file.end()) : "nothing";
}

void write(const std::string& text) {
    std::string error;
    check(write_file(kFolder + "/hdr.txt", {reinterpret_cast<const uint8_t*>(text.data()), text.size()}, error), "a file is there: " + error);
}

// Whether the next start has to go without HDR.
bool is_refused() { return !HdrTrial::refuses(kFolder).empty(); }

// A start on this chip up to the moment at which HDR is there. The context for it is made before anybody knows the chip.
HdrTrial start(const std::string& chip) {
    HdrTrial trial;
    trial.start(kFolder);
    trial.begin();
    trial.know(chip);
    trial.begin();
    return trial;
}

// Nobody plays on: the next start hears of it, and what is known of chips stays.
void check_left() {
    HdrTrial trial;
    trial.start(kFolder);
    trial.begin();
    check_same(notes(), "on trial, moved 0\n", "it is on the disk before there is anything for HDR");
    check(trial.looks(), "and the program looks for itself");
    trial.know(kOne);
    trial.walk(HdrTrial::kEnough - 1, true);
    check_same(HdrTrial::refuses(kFolder), "The start before had HDR, and nobody played on with it", "a few steps too few");
    HdrTrial::forget(kFolder);
    check(!is_refused() && notes() == "nothing", "it is over once somebody has heard of it: " + notes());
}

void check_played() {
    HdrTrial trial = start(kOne);
    trial.walk(HdrTrial::kEnough / 2, true);
    trial.walk(HdrTrial::kEnough / 2, true);
    check_same(notes(), "good on Radeon One\n", "Link has walked for long enough");
    trial.begin();
    check_same(notes(), "good on Radeon One\n", "nothing is on trial any more, also when HDR comes once more");
    // The next starts on the same chip never write anything.
    HdrTrial next;
    next.start(kFolder);
    next.begin();
    check(!is_refused(), "it waits for the name of the chip");
    next.know(kOne);
    check(!is_refused(), "and that is a good one");
}

// The pictures get to Windows and move, but nobody says that they see them.
void check_counted() {
    const std::string good = "good on Radeon One\n";
    const auto look = [&](int number) {
        check(!is_refused(), "counted: start " + std::to_string(number) + " has HDR");
        HdrTrial trial = start(kOther);
        check(is_refused(), "counted: if that one ends before its pictures move it was the last, however many did before");
        trial.see();
        trial.see();
        check_same(notes(), "on trial, moved " + std::to_string(number) + "\n" + good, "counted: once for each start");
        check(!trial.looks(), "counted: nobody has to look again");
        return trial;
    };
    for (int number = 1; number <= HdrTrial::kTries; number++) look(number);
    check_same(HdrTrial::refuses(kFolder), "The last 3 starts had HDR, and nobody played on with it", "counted: after the third in a row it goes off");
    HdrTrial::forget(kFolder);
    // Every sign of the player begins it anew, also in the same start.
    look(1);
    HdrTrial trial = look(2);
    trial.leave();
    check_same(notes(), good, "counted: whoever finds the way out has seen something");
    trial.begin();
    trial.see();
    check_same(notes(), "on trial, moved 1\n" + good, "counted: and then it is the first one again");
    // A start without HDR lies between two with it, and is not one of them.
    HdrTrial without;
    without.start(kFolder);
    without.know(kOther);
    without.see();
    without.walk(HdrTrial::kEnough - 1, false);
    check_same(notes(), "on trial, moved 1\n" + good, "counted: a start without HDR says nothing");
    look(2);
    trial = look(3);
    trial.walk(HdrTrial::kEnough, true);
    check(!is_refused(), "counted: somebody has played on in the last of them");
    // 3.0.0 did not look, so nobody knows. It has one more try, and all that belongs to it.
    write("on trial\n" + good);
    for (int number = 1; number <= HdrTrial::kTries; number++) look(number);
    check(is_refused(), "counted: the same after 3.0.0");
    write("on trial, moved some\n" + good);
    check(is_refused(), "counted: what nobody can read is no reason for another try");
    HdrTrial::forget(kFolder);
}

// Another card in the same PC, or the same folder on a stick.
void check_other_chip() {
    HdrTrial trial = start(kOther);
    check_same(notes(), "on trial, moved 0\ngood on Radeon One\n", "another chip is on trial");
    HdrTrial::forget(kFolder);
    check_same(notes(), "good on Radeon One\n", "the good one stays good");
    trial = start(kOther);
    trial.trust();
    check_same(notes(), "good on Radeon One\ngood on GeForce/PCIe/SSE2\n", "the player has said that it can stay");
    start(kOne);
    check(!is_refused(), "both are good now");
}

// It could not come, or the window has gone to a display without it. Then the picture is there, but nobody has seen HDR.
void check_not_shown() {
    HdrTrial trial = start("A third one");
    trial.walk(HdrTrial::kEnough - 1, true);
    trial.walk(HdrTrial::kEnough - 1, false);
    check(is_refused(), "each of the two is counted by itself");
    trial.walk(1, false);
    check_same(notes(), "good on Radeon One\ngood on GeForce/PCIe/SSE2\n", "the trial is over, and that chip is not known to be good");
    trial.begin();
    check(is_refused(), "the next time it is on trial again");
    trial.leave();
    check(!is_refused(), "whoever finds the way out has seen something");
    start("A third one");
    check(is_refused(), "and the next start has another trial");
    HdrTrial::forget(kFolder);
}

void check_nothing() {
    const std::string before = notes();
    HdrTrial none;
    none.know(kOne);
    none.begin();
    none.walk(2 * HdrTrial::kEnough, true);
    none.see();
    none.trust();
    none.leave();
    check_same(notes(), before, "without a folder nothing is written");
    write("good on Radeon One\r\n\n\nsomething else\non trial, moved 0");
    check(is_refused(), "odd lines do no harm");
    HdrTrial::forget("no/such/folder");
    check(HdrTrial::refuses("no/such/folder").empty(), "nor does a folder that is not there");
}

}  // namespace

int main() {
    std::error_code unknown;
    std::filesystem::remove_all(kFolder, unknown);
    std::filesystem::create_directories(kFolder, unknown);
    check(!is_refused(), "a first start finds nothing");
    check_left();
    check_played();
    check_counted();
    check_other_chip();
    check_not_shown();
    check_nothing();
    std::filesystem::remove_all(kFolder, unknown);
    return result();
}
