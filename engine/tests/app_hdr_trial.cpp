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
    check_same(notes(), "on trial\n", "it is on the disk before there is anything for HDR");
    check(trial.is_on(), "and the program can ask for it");
    trial.know(kOne);
    trial.walk(HdrTrial::kEnough - 1, true);
    check(HdrTrial::was_left(kFolder), "a few steps too few");
    HdrTrial::forget(kFolder);
    check(!HdrTrial::was_left(kFolder) && notes() == "nothing", "it is over once somebody has heard of it: " + notes());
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
    check(!HdrTrial::was_left(kFolder), "it waits for the name of the chip");
    next.know(kOne);
    check(!HdrTrial::was_left(kFolder), "and that is a good one");
}

// Another card in the same PC, or the same folder on a stick.
void check_other_chip() {
    HdrTrial trial = start(kOther);
    check_same(notes(), "on trial\ngood on Radeon One\n", "another chip is on trial");
    HdrTrial::forget(kFolder);
    check_same(notes(), "good on Radeon One\n", "the good one stays good");
    trial = start(kOther);
    trial.trust();
    check_same(notes(), "good on Radeon One\ngood on GeForce/PCIe/SSE2\n", "the player has said that it can stay");
    start(kOne);
    check(!HdrTrial::was_left(kFolder), "both are good now");
}

// It could not come, or the window has gone to a display without it. Then the picture is there, but nobody has seen HDR.
void check_not_shown() {
    HdrTrial trial = start("A third one");
    trial.walk(HdrTrial::kEnough - 1, true);
    trial.walk(HdrTrial::kEnough - 1, false);
    check(HdrTrial::was_left(kFolder), "each of the two is counted by itself");
    trial.walk(1, false);
    check_same(notes(), "good on Radeon One\ngood on GeForce/PCIe/SSE2\n", "the trial is over, and that chip is not known to be good");
    trial.begin();
    check(HdrTrial::was_left(kFolder), "the next time it is on trial again");
    trial.leave();
    check(!HdrTrial::was_left(kFolder), "whoever finds the way out has seen something");
    start("A third one");
    check(HdrTrial::was_left(kFolder), "and the next start has another trial");
    HdrTrial::forget(kFolder);
}

void check_nothing() {
    const std::string before = notes();
    HdrTrial none;
    none.know(kOne);
    none.begin();
    none.walk(2 * HdrTrial::kEnough, true);
    none.trust();
    none.leave();
    check_same(notes(), before, "without a folder nothing is written");
    write("good on Radeon One\r\n\n\nsomething else\non trial");
    check(HdrTrial::was_left(kFolder), "odd lines do no harm");
    HdrTrial::forget("no/such/folder");
    check(!HdrTrial::was_left("no/such/folder"), "nor does a folder that is not there");
}

}  // namespace

int main() {
    std::error_code unknown;
    std::filesystem::remove_all(kFolder, unknown);
    std::filesystem::create_directories(kFolder, unknown);
    check(!HdrTrial::was_left(kFolder), "a first start finds nothing");
    check_left();
    check_played();
    check_other_chip();
    check_not_shown();
    check_nothing();
    std::filesystem::remove_all(kFolder, unknown);
    return result();
}
